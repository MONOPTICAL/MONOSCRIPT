// The only code that handles curl's variadic API. D owns all language objects.
// A transfer runs inside the calls that wait for it: ms_transfer_start, _status, _read, _write. There is no thread behind it.
#include <curl/curl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#ifdef _WIN32
#include <windows.h>
#define pause_ms(ms) Sleep(ms)
#else
#include <dlfcn.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#define pause_ms(ms) usleep((ms) * 1000)
#endif

#if LIBCURL_VERSION_NUM < 0x073e00
#error "libcurl 7.62 or newer is required"
#endif

enum {
    QUEUE_LIMIT = 256 * 1024, // A streamed body waits here until somebody reads it. curl stops the peer at this point.
    SLICE = 20,               // Cancellation is noticed at most this many milliseconds later.
};
// Error codes of mono.net.http
enum { INVALID = -1, FAILED = -2, LIMIT = -3, TIMED_OUT = -4, TLS = -5, CANCELED = -6 };

// Every libcurl function used here. Linux resolves them on the first request, so
// programs without HTTP neither need libcurl nor pay for loading it and OpenSSL.
#define CURL_FUNCTIONS(X) \
    X(global_init) X(version_info) X(easy_init) X(easy_setopt) X(easy_pause) \
    X(easy_getinfo) X(easy_cleanup) X(slist_append) X(slist_free_all) \
    X(multi_init) X(multi_add_handle) X(multi_remove_handle) X(multi_perform) \
    X(multi_wait) X(multi_info_read) X(multi_cleanup)

#define FIELD(name) __typeof__(&curl_##name) name;
static struct { CURL_FUNCTIONS(FIELD) } api;
#undef FIELD

static const char *unavailable; // Why requests cannot run. Written once by load().

static void start(void) {
    // No curl_global_cleanup at exit: unfinished tasks may still be inside a transfer.
    if (api.global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        unavailable = "http: libcurl initialization failed";
        return;
    }
    const curl_version_info_data *info = api.version_info(CURLVERSION_NOW);
    if (!info || !(info->features & CURL_VERSION_SSL) || !(info->features & CURL_VERSION_ASYNCHDNS))
        unavailable = "http: TLS or asynchronous DNS unavailable";
}

#ifdef _WIN32
static BOOL CALLBACK load(PINIT_ONCE once, PVOID parameter, PVOID *context) {
    (void)once; (void)parameter; (void)context;
#define BIND(name) api.name = curl_##name;
    CURL_FUNCTIONS(BIND)
#undef BIND
    start();
    return TRUE;
}

static void ensure_loaded(void) {
    static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
    InitOnceExecuteOnce(&once, load, NULL, NULL);
}
#else
extern void GC_disable(void);
extern void GC_enable(void);

static void load_library(void) {
    void *library = dlopen("libcurl.so.4", RTLD_NOW | RTLD_LOCAL);
    if (!library) {
        unavailable = "http: cannot load libcurl.so.4";
        return;
    }
#define BIND(name) \
    if (!(api.name = (__typeof__(api.name))dlsym(library, "curl_" #name))) { \
        unavailable = "http: incompatible libcurl.so.4"; \
        return; \
    }
    CURL_FUNCTIONS(BIND)
#undef BIND
    // OpenSSL frees its state in its own exit handler while unfinished tasks still use it.
    // The first initialization decides, so opt out before curl does it. dlsym also searches
    // libcurl's dependencies and finds nothing when curl uses another TLS library.
    int (*init_crypto)(unsigned long long, const void *) =
        (int (*)(unsigned long long, const void *))dlsym(library, "OPENSSL_init_crypto");
    if (init_crypto) init_crypto(0x00080000ULL, NULL); // OPENSSL_INIT_NO_ATEXIT
    start();
}

static void load(void) {
    // Boehm walks the loaded libraries with all threads stopped. It would deadlock
    // on the loader lock if this thread were stopped inside dlopen.
    GC_disable();
    load_library();
    GC_enable();
}

static void ensure_loaded(void) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load);
}
#endif

// Bytes [start, length) are not taken yet
struct Buffer {
    char *data;
    size_t start, length, capacity;
};

struct Transfer {
    CURL *curl;
    CURLM *multi;
    struct curl_slist *list;
    struct Buffer headers, body, upload;
    size_t header_bytes, header_limit;
    long long body_bytes, body_limit; // body_limit < 0: unlimited
    long long upload_left;            // bytes still allowed by the declared length, < 0: unknown length
    enum { EXPECT_STATUS, INTERIM_FIELDS, FINAL_FIELDS } section;
    const char *error;
    const volatile int *closing, *cancel;
    long long moved;  // grows with every byte in either direction, so an idle connection is visible
    int idle_limit;   // milliseconds, 0: none
    int streaming;    // the body may wait for a reader, so its size in memory is bounded
    int ready;        // the final header block is complete
    int upload_ended;
    int receive_paused, send_paused;
    int done, result; // result: 0 or an error code
};

static long long now_ms(void) {
#ifdef _WIN32
    return (long long)GetTickCount64();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
#endif
}

static size_t append(struct Transfer *t, struct Buffer *b, const char *src, size_t n) {
    if (b->start && b->length + n > b->capacity) { // reuse the space of the bytes already taken
        memmove(b->data, b->data + b->start, b->length - b->start);
        b->length -= b->start;
        b->start = 0;
    }
    size_t end = b->length + n;
    if (end > b->capacity) {
        size_t capacity = b->capacity ? b->capacity : 1024;
        while (capacity < end) capacity *= 2;
        char *next = realloc(b->data, capacity);
        if (!next) {
            t->error = "http: allocation failed";
            return 0;
        }
        b->data = next;
        b->capacity = capacity;
    }
    if (n) memcpy(b->data + b->length, src, n);
    b->length = end;
    return n;
}

static size_t waiting(const struct Buffer *b) { return b->length - b->start; }

// Moves up to n bytes out. The free space at the front returns when the buffer is empty.
static size_t take(struct Buffer *b, char *out, size_t n) {
    if (n > waiting(b)) n = waiting(b);
    if (n) memcpy(out, b->data + b->start, n);
    b->start += n;
    if (b->start == b->length) b->start = b->length = 0;
    return n;
}

// libcurl sets size to 1 for all callbacks.
static size_t receive_body(char *data, size_t size, size_t n, void *context) {
    struct Transfer *t = context;
    if (size != 1 || (t->body_limit >= 0 && (long long)n > t->body_limit - t->body_bytes)) {
        t->error = "http: body too large";
        return 0;
    }
    if (t->streaming && waiting(&t->body) >= QUEUE_LIMIT) {
        t->receive_paused = 1; // curl keeps these bytes and offers them again
        return CURL_WRITEFUNC_PAUSE;
    }
    if (append(t, &t->body, data, n) != n) return 0;
    t->body_bytes += n;
    t->moved += n;
    return n;
}

static size_t send_body(char *out, size_t size, size_t n, void *context) {
    struct Transfer *t = context;
    size_t taken = take(&t->upload, out, size * n);
    if (!taken && !t->upload_ended) {
        t->send_paused = 1;
        return CURL_READFUNC_PAUSE;
    }
    t->moved += taken;
    return taken;
}

// RFC 9110 sections 5.1 and 5.5. Callback data has no terminating NUL.
// Return the separator so request-only rules can reuse the parsed name.
static const char *field_separator(const char *line, size_t len) {
    const char *colon = memchr(line, ':', len);
    if (!colon || colon == line) return NULL;
    static const char punctuation[] = "!#$%&'*+-.^_`|~";
    for (const char *p = line; p < colon; ++p) {
        unsigned char c = *p;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || memchr(punctuation, c, sizeof(punctuation) - 1)) continue;
        return NULL;
    }
    for (const char *p = colon + 1; p < line + len; ++p) {
        unsigned char c = *p;
        if ((c < 32 && c != '\t') || c == 127) return NULL;
    }
    return colon;
}

static size_t receive_header(char *data, size_t size, size_t n, void *context) {
    struct Transfer *t = context;
    if (size != 1 || n > t->header_limit - t->header_bytes) {
        t->error = "http: headers too large";
        return 0;
    }
    t->header_bytes += n;
    t->moved += n;
    size_t len = n;
    if (len && data[len - 1] == '\n') {
        --len;
        if (len && data[len - 1] == '\r') --len;
    }
    if (!len) {
        if (t->section == INTERIM_FIELDS) t->section = EXPECT_STATUS;
        else if (t->section == FINAL_FIELDS) t->ready = 1;
        return n;
    }
    // Only the first line of a response can be a status line. After the
    // final blank line libcurl may still supply trailers, never a new status.
    if (t->section == EXPECT_STATUS && len >= 5 && !memcmp(data, "HTTP/", 5)) {
        const char *code = memchr(data, ' ', len);
        while (code && code < data + len && *code == ' ') ++code;
        t->section = code && code < data + len && *code == '1' ? INTERIM_FIELDS : FINAL_FIELDS;
        t->headers.length = 0; // Keep counting the bytes of discarded interim fields.
        return n;
    }
    if (!field_separator(data, len)) {
        t->error = "http: malformed response header";
        return 0;
    }
    if (!append(t, &t->headers, data, len) || !append(t, &t->headers, "", 1)) return 0;
    return n;
}

static int valid_request_header(const char *line, size_t len) {
    const char *colon = field_separator(line, len);
    if (!colon) return 0;
    const char *reserved[] = {"Host", "Content-Length", "Transfer-Encoding", "Connection", "Upgrade", "Trailer"};
    for (size_t i = 0; i < sizeof(reserved) / sizeof(*reserved); ++i)
        if (strlen(reserved[i]) == (size_t)(colon - line) && !strncasecmp(line, reserved[i], colon - line)) return 0;
    const char *value = colon + 1;
    while (*value == ' ' || *value == '\t') value++;
    return *value != 0; // curl interprets an empty value as a command to remove a header.
}

// CONNECT is not a request for a resource. Lower case is most likely a mistake: methods are case-sensitive.
static int valid_method(const char *method) {
    if (!*method || strlen(method) > 32 || !strcmp(method, "CONNECT")) return 0;
    for (const char *p = method; *p; ++p)
        if (!(*p >= 'A' && *p <= 'Z') && !(*p == '-' && p > method)) return 0;
    return 1;
}

static int stopped(const struct Transfer *t) {
    return (t->closing && *t->closing) || (t->cancel && *t->cancel);
}

static void finish(struct Transfer *t, CURLcode code) {
    long status = 0;
    t->done = 1;
    t->result = 0;
    if (code == CURLE_OK && api.easy_getinfo(t->curl, CURLINFO_RESPONSE_CODE, &status) == CURLE_OK &&
        status >= 100 && status <= 599) {
        t->ready = 1;
    } else if (t->error) {
        t->result = LIMIT;
    } else if (code == CURLE_WEIRD_SERVER_REPLY) {
        // Some parser errors (e.g. a NUL) occur before receive_header runs.
        t->error = "http: malformed response";
        t->result = LIMIT;
    } else if (code == CURLE_OPERATION_TIMEDOUT) {
        t->error = "http: timed out";
        t->result = TIMED_OUT;
    } else if (code == CURLE_PEER_FAILED_VERIFICATION || code == CURLE_SSL_CONNECT_ERROR ||
               code == CURLE_SSL_CACERT_BADFILE) {
        t->error = "http: TLS verification or handshake failed";
        t->result = TLS;
    } else if (code == CURLE_URL_MALFORMAT || code == CURLE_LOGIN_DENIED) {
        t->error = "http: invalid URL";
        t->result = INVALID;
    } else {
        t->error = "http: transfer failed";
        t->result = FAILED;
    }
}

static int fail(struct Transfer *t, int code, const char *message) {
    t->done = 1;
    t->error = message;
    return t->result = code;
}

// Tells curl which directions may go on. It can call receive_body right here.
static void resume(struct Transfer *t) {
    api.easy_pause(t->curl, (t->receive_paused ? CURLPAUSE_RECV : 0) | (t->send_paused ? CURLPAUSE_SEND : 0));
}

enum Goal { HEADERS, BODY, WHOLE, SENT };

static int reached(const struct Transfer *t, enum Goal goal) {
    if (t->done) return 1;
    if (goal == HEADERS) return t->ready;
    if (goal == BODY) return waiting(&t->body) > 0;
    if (goal == SENT) return !waiting(&t->upload);
    return 0;
}

// Runs the transfer until the goal, the end or an error. 0 or an error code.
static int run(struct Transfer *t, enum Goal goal) {
    long long moved = t->moved, since = now_ms();
    while (!reached(t, goal)) {
        if (stopped(t)) return fail(t, CANCELED, "http: canceled");
        int running, count;
        if (api.multi_perform(t->multi, &running) != CURLM_OK) return fail(t, FAILED, "http: transfer failed");
        for (CURLMsg *message; (message = api.multi_info_read(t->multi, &count));)
            if (message->msg == CURLMSG_DONE) finish(t, message->data.result);
        if (reached(t, goal)) break;
        long long before = now_ms();
        if (t->moved != moved) { moved = t->moved; since = before; }
        long long wait = SLICE;
        if (t->idle_limit > 0) {
            long long rest = t->idle_limit - (before - since);
            if (rest <= 0) return fail(t, TIMED_OUT, "http: timed out");
            if (rest < wait) wait = rest;
        }
        int ready = 0;
        if (api.multi_wait(t->multi, NULL, 0, (int)wait, &ready) != CURLM_OK) return fail(t, FAILED, "http: transfer failed");
        // Without a socket to watch, for example during a name lookup, old versions return at once.
        if (!ready && now_ms() == before) pause_ms(1);
    }
    return t->done ? t->result : 0;
}

void ms_transfer_free(struct Transfer *t) {
    if (!t) return;
    if (t->multi && t->curl) api.multi_remove_handle(t->multi, t->curl);
    if (t->curl) api.easy_cleanup(t->curl);
    if (t->multi) api.multi_cleanup(t->multi);
    if (t->list) api.slist_free_all(t->list);
    free(t->headers.data);
    free(t->body.data);
    free(t->upload.data);
    free(t);
}

static int add_header(struct Transfer *t, const char *line) {
    struct curl_slist *next = api.slist_append(t->list, line);
    if (next) t->list = next;
    return next != NULL;
}

// Checks the request and connects nothing yet. Returns NULL and an error code on failure; messages never echo user data.
// upload: the body comes later through ms_transfer_write, upload_length bytes or < 0 for an unknown size.
// unix_socket: the path to connect to instead of the host in the URL, empty for TCP.
// timeout: milliseconds for the whole transfer, 0 for none, < 0 when the time is already over.
struct Transfer *ms_transfer_start(const char *method, const char *url, const char *unix_socket,
                                   const char *const *headers, int count,
                                   const char *data, int length, int upload, long long upload_length, int streaming,
                                   int connect_timeout, long long timeout, int idle_timeout, int header_limit, long long body_limit,
                                   const volatile int *closing, const volatile int *cancel, int *result, const char **error) {
    *result = INVALID;
    *error = "http: invalid request";
    if (!method || !url || !valid_method(method)) return NULL;
    const int get = !strcmp(method, "GET"), head = !strcmp(method, "HEAD"), post = !strcmp(method, "POST");
    if ((get || head || !strcmp(method, "TRACE")) && (length || upload)) return NULL;
    if (connect_timeout < 0 || idle_timeout < 0 || header_limit < 0) return NULL;
    if (!upload && body_limit >= 0 && length > body_limit) {
        *result = LIMIT;
        *error = "http: body too large";
        return NULL;
    }
    const char *host = !strncasecmp(url, "https://", 8) ? url + 8 :
                       !strncasecmp(url, "http://", 7) ? url + 7 : NULL;
    if (!host || !*host || strchr("/?#", *host) || memchr(host, '@', strcspn(host, "/?#"))) return NULL;
    for (const unsigned char *p = (const unsigned char *)url; *p; ++p)
        if (*p <= 32 || *p == 127 || *p == '\\') return NULL;
    ensure_loaded();
    if (unavailable) { *result = FAILED; *error = unavailable; return NULL; }
    const int local = unix_socket && *unix_socket;
    if (local && !(api.version_info(CURLVERSION_NOW)->features & CURL_VERSION_UNIX_SOCKETS)) {
        *result = FAILED;
        *error = "http: Unix sockets unavailable";
        return NULL;
    }
    if (timeout < 0) { *result = TIMED_OUT; *error = "http: timed out"; return NULL; }

    struct Transfer *t = calloc(1, sizeof *t);
    *result = FAILED;
    *error = "http: transport setup failed";
    if (!t) return NULL;
    t->header_limit = header_limit;
    t->body_limit = body_limit;
    t->upload_left = upload ? upload_length : -1;
    t->idle_limit = idle_timeout;
    t->streaming = streaming;
    t->closing = closing;
    t->cancel = cancel;
    if (!(t->curl = api.easy_init()) || !(t->multi = api.multi_init())) goto failed;
    size_t remaining = header_limit;
    int typed = 0;
    for (int i = 0; i < count; i++) {
        size_t len = headers[i] ? strlen(headers[i]) : 0;
        if (!len || !valid_request_header(headers[i], len)) {
            *result = INVALID;
            *error = "http: invalid request header";
            goto failed;
        }
        size_t n = len + 2;
        if (n > remaining) {
            *result = LIMIT;
            *error = "http: headers too large";
            goto failed;
        }
        remaining -= n;
        typed |= !strncasecmp(headers[i], "Content-Type:", 13);
        if (!add_header(t, headers[i])) goto failed;
    }
#define SET(option, value) do { if (api.easy_setopt(t->curl, CURLOPT_##option, value) != CURLE_OK) goto failed; } while (0)
    SET(URL, url);
    SET(DISALLOW_USERNAME_IN_URL, 1L);
    // A dynamically linked runtime can be older than the build headers.
    // The protocol mask works back to our minimum version, unlike PROTOCOLS_STR.
#ifdef CURL_IGNORE_DEPRECATION
    CURL_IGNORE_DEPRECATION(SET(PROTOCOLS, (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));)
#else
    SET(PROTOCOLS, (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));
#endif
    SET(PROXY, "");
    if (local) SET(UNIX_SOCKET_PATH, unix_socket);
    SET(FOLLOWLOCATION, 0L); // http.ms follows redirects itself: curl keeps CUSTOMREQUEST even after a 303
    SET(NOSIGNAL, 1L);
    SET(CONNECTTIMEOUT_MS, connect_timeout ? (long)connect_timeout : 0x7fffffffL); // 0 would mean 300 seconds
    SET(TIMEOUT_MS, timeout > 0x7fffffff ? 0x7fffffffL : (long)timeout);
#if LIBCURL_VERSION_NUM >= 0x075700
    // Do not wait for the resolver thread after a timeout or cancellation. Older runtimes do not know the option.
    (void)api.easy_setopt(t->curl, CURLOPT_QUICK_EXIT, 1L);
#endif
    SET(SSL_VERIFYPEER, 1L);
    SET(SSL_VERIFYHOST, 2L);
    const char *ca = getenv("SSL_CERT_FILE");
    if (ca && *ca) SET(CAINFO, ca);
    SET(HEADERFUNCTION, receive_header);
    SET(HEADERDATA, t);
    SET(WRITEFUNCTION, receive_body);
    SET(WRITEDATA, t);
    if (head) SET(NOBODY, 1L);
    else if (upload) {
        SET(UPLOAD, 1L);
        SET(CUSTOMREQUEST, method);
        SET(INFILESIZE_LARGE, (curl_off_t)(upload_length < 0 ? -1 : upload_length));
        SET(READFUNCTION, send_body);
        SET(READDATA, t);
        // The body starts at once instead of waiting a second for "100 Continue".
        if (!add_header(t, "Expect:")) goto failed;
    } else if (post || length || !strcmp(method, "PUT") || !strcmp(method, "PATCH")) {
        SET(POSTFIELDSIZE, (long)length);
        // A pointer stored only in libcurl's heap is not a root for Boehm GC.
        SET(COPYPOSTFIELDS, length ? data : "");
        if (!post) {
            SET(CUSTOMREQUEST, method);
            // curl would call any body a submitted form.
            if (!typed && !add_header(t, "Content-Type:")) goto failed;
        }
    } else if (!get) SET(CUSTOMREQUEST, method);
    SET(HTTPHEADER, t->list);
#undef SET
    if (api.multi_add_handle(t->multi, t->curl) != CURLM_OK) goto failed;
    *result = 0;
    return t;
failed:
    ms_transfer_free(t);
    return NULL;
}

extern void ms_http_fields(void *headers, const char *fields, size_t fields_len);
extern void ms_http_body(void *body, const char *bytes, size_t bytes_len);

const char *ms_transfer_error(const struct Transfer *t) { return t->error ? t->error : "http: transfer failed"; }

// Waits for the final headers. Positive values are HTTP statuses.
int ms_transfer_status(struct Transfer *t) {
    // An error after the headers belongs to the body: the reader will get it there.
    run(t, HEADERS);
    if (!t->ready || (t->result == CANCELED && stopped(t))) return t->result ? t->result : FAILED;
    long status = 0;
    if (api.easy_getinfo(t->curl, CURLINFO_RESPONSE_CODE, &status) != CURLE_OK || status < 100 || status > 599)
        return fail(t, FAILED, "http: invalid response status");
    return (int)status;
}

// Trailers appear here after the end of the body.
void ms_transfer_headers(struct Transfer *t, void *out) { ms_http_fields(out, t->headers.data, t->headers.length); }

// Up to n bytes, 0 at the end of the body.
int ms_transfer_read(struct Transfer *t, char *out, int n) {
    if (n <= 0) return 0;
    if (!waiting(&t->body)) {
        int code = run(t, BODY);
        if (!waiting(&t->body)) return code;
    }
    int taken = (int)take(&t->body, out, n);
    if (t->receive_paused && waiting(&t->body) < QUEUE_LIMIT / 2 && !t->done) {
        t->receive_paused = 0;
        resume(t);
    }
    return taken;
}

// The rest of the body in one piece.
int ms_transfer_read_all(struct Transfer *t, void *out) {
    t->streaming = 0;
    if (t->receive_paused && !t->done) {
        t->receive_paused = 0;
        resume(t);
    }
    int code = run(t, WHOLE);
    if (code) return code;
    if (waiting(&t->body) > 0x7fffffff) return fail(t, LIMIT, "http: body too large");
    ms_http_body(out, t->body.data + t->body.start, waiting(&t->body));
    t->body.start = t->body.length = 0;
    return 0;
}

// Returns when curl has taken all bytes. If the server has already answered, they are dropped: the answer explains why.
int ms_transfer_write(struct Transfer *t, const char *data, int n, int last) {
    if (t->upload_ended || (t->upload_left >= 0 && (n > t->upload_left || (last && n < t->upload_left)))) {
        t->error = "http: wrong body length";
        return INVALID;
    }
    if (t->upload_left >= 0) t->upload_left -= n;
    if (last) t->upload_ended = 1;
    if (t->done) return t->result;
    if (append(t, &t->upload, data, n) != (size_t)n) return fail(t, FAILED, "http: allocation failed");
    if (t->send_paused) {
        t->send_paused = 0;
        resume(t);
    }
    return n ? run(t, SENT) : 0;
}
