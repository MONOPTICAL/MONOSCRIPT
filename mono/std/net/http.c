// The only code that handles curl's variadic API. D owns all language objects.
#include <curl/curl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <pthread.h>
#endif

#if LIBCURL_VERSION_NUM < 0x073e00
#error "libcurl 7.62 or newer is required"
#endif

enum { HEADER_LIMIT = 65536, BODY_LIMIT = 8 * 1024 * 1024 };

// Every libcurl function used here. Linux resolves them on the first request, so
// programs without HTTP neither need libcurl nor pay for loading it and OpenSSL.
#define CURL_FUNCTIONS(X) \
    X(global_init) X(version_info) X(easy_init) X(easy_setopt) X(easy_perform) \
    X(easy_getinfo) X(easy_cleanup) X(slist_append) X(slist_free_all)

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

struct Buffer {
    char *data;
    size_t length, capacity;
};

struct Transfer {
    struct Buffer headers, body;
    size_t header_bytes;
    enum { EXPECT_STATUS, INTERIM_FIELDS, FINAL_FIELDS } section;
    const char *error;
};

static size_t append(struct Transfer *t, struct Buffer *b, const char *src, size_t n) {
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

// libcurl sets size to 1 for both callbacks.
static size_t receive_body(char *data, size_t size, size_t n, void *context) {
    struct Transfer *t = context;
    if (size != 1 || n > BODY_LIMIT - t->body.length) {
        t->error = "http: body too large";
        return 0;
    }
    return append(t, &t->body, data, n);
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
    if (size != 1 || n > HEADER_LIMIT - t->header_bytes) {
        t->error = "http: headers too large";
        return 0;
    }
    t->header_bytes += n;
    size_t len = n;
    if (len && data[len - 1] == '\n') {
        --len;
        if (len && data[len - 1] == '\r') --len;
    }
    if (!len) {
        if (t->section == INTERIM_FIELDS) t->section = EXPECT_STATUS;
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

extern void ms_http_store(void *headers, void *body, const char *fields, size_t fields_len,
                          const char *bytes, size_t bytes_len);

// Positive values are HTTP statuses. Errors use stable codes and never echo user data.
int ms_http_transfer(const char *method, const char *url, const char *const *headers, int count,
                     const char *data, int length, void *out_headers, void *out_body, const char **error) {
    *error = "http: invalid request";
    if (!method || !url) return -1;
    int post = !strcmp(method, "POST");
    if (!post && (strcmp(method, "GET") || length)) return -1;
    if (length > BODY_LIMIT) { *error = "http: body too large"; return -3; }
    const char *host = !strncasecmp(url, "https://", 8) ? url + 8 :
                       !strncasecmp(url, "http://", 7) ? url + 7 : NULL;
    if (!host || !*host || strchr("/?#", *host) || memchr(host, '@', strcspn(host, "/?#"))) return -1;
    for (const unsigned char *p = (const unsigned char *)url; *p; ++p)
        if (*p <= 32 || *p == 127 || *p == '\\') return -1;
    ensure_loaded();
    if (unavailable) { *error = unavailable; return -2; }

    struct Transfer t = {0};
    struct curl_slist *list = NULL;
    int result = -2;
    *error = "http: transport setup failed";
    CURL *curl = api.easy_init();
    if (!curl) return result;
    size_t remaining = HEADER_LIMIT;
    for (int i = 0; i < count; i++) {
        size_t len = headers[i] ? strlen(headers[i]) : 0;
        if (!len || !valid_request_header(headers[i], len)) {
            result = -1;
            *error = "http: invalid request header";
            goto done;
        }
        size_t n = len + 2;
        if (n > remaining) {
            result = -3;
            *error = "http: headers too large";
            goto done;
        }
        remaining -= n;
        struct curl_slist *next = api.slist_append(list, headers[i]);
        if (!next) goto done;
        list = next;
    }
#define SET(option, value) do { if (api.easy_setopt(curl, CURLOPT_##option, value) != CURLE_OK) goto done; } while (0)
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
    SET(FOLLOWLOCATION, 0L);
    SET(NOSIGNAL, 1L);
    SET(CONNECTTIMEOUT_MS, 3000L);
    SET(TIMEOUT_MS, 5000L);
    SET(SSL_VERIFYPEER, 1L);
    SET(SSL_VERIFYHOST, 2L);
    const char *ca = getenv("SSL_CERT_FILE");
    if (ca && *ca) SET(CAINFO, ca);
    SET(HTTPHEADER, list);
    SET(HEADERFUNCTION, receive_header);
    SET(HEADERDATA, &t);
    SET(WRITEFUNCTION, receive_body);
    SET(WRITEDATA, &t);
    if (post) {
        SET(POSTFIELDSIZE, (long)length);
        // A pointer stored only in libcurl's heap is not a root for Boehm GC.
        SET(COPYPOSTFIELDS, length ? data : "");
    }
#undef SET
    CURLcode code = api.easy_perform(curl);
    long status = 0;
    if (code == CURLE_OK && api.easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status) == CURLE_OK &&
        status >= 100 && status <= 599) {
        ms_http_store(out_headers, out_body, t.headers.data, t.headers.length, t.body.data, t.body.length);
        result = (int)status;
    } else if (t.error) {
        *error = t.error;
        result = -3;
    } else if (code == CURLE_WEIRD_SERVER_REPLY) {
        // Some parser errors (e.g. a NUL) occur before receive_header runs.
        *error = "http: malformed response";
        result = -3;
    } else if (code == CURLE_OPERATION_TIMEDOUT) {
        *error = "http: timed out";
        result = -4;
    } else if (code == CURLE_PEER_FAILED_VERIFICATION || code == CURLE_SSL_CONNECT_ERROR ||
               code == CURLE_SSL_CACERT_BADFILE) {
        *error = "http: TLS verification or handshake failed";
        result = -5;
    } else if (code == CURLE_URL_MALFORMAT || code == CURLE_LOGIN_DENIED) {
        *error = "http: invalid URL";
        result = -1;
    } else *error = "http: transfer failed";
done:
    api.easy_cleanup(curl);
    api.slist_free_all(list);
    free(t.headers.data);
    free(t.body.data);
    return result;
}
