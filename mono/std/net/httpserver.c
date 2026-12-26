// HTTP/1.1 request parser of mono.net.httpserver on llhttp. No input or output here: httpserver.ms owns the socket.
// All memory comes from the collector, so an abandoned connection leaves nothing behind.
#include "../../../third_party/llhttp/llhttp.h"
#include <string.h>

extern void *GC_malloc(size_t);
extern void *GC_malloc_atomic(size_t);

struct Bytes {
    char *data;
    size_t length, capacity;
};

struct Parser {
    llhttp_t http;
    struct Bytes target, fields, body; // fields: "Name: value\0" for each header, then for each trailer
    size_t head_bytes, head_limit;     // the start line, headers, trailers and chunk extensions share one limit
    long long body_bytes, body_limit;  // body_limit < 0: unlimited
    enum { HEAD, BODY, COMPLETE, BROKEN } state;
    int keep_alive;
    int status;        // the answer to a broken request
    const char *error;
};

static int refuse(struct Parser *p, int status, const char *error) {
    if (!p->status) {
        p->status = status;
        p->error = error;
    }
    return -1;
}

static int append(struct Parser *p, struct Bytes *b, const char *data, size_t n) {
    if (b->length + n > b->capacity) {
        size_t capacity = b->capacity ? b->capacity : 512;
        while (capacity < b->length + n) capacity *= 2;
        char *next = GC_malloc_atomic(capacity);
        if (!next) return refuse(p, 500, "out of memory");
        if (b->length) memcpy(next, b->data, b->length);
        b->data = next;
        b->capacity = capacity;
    }
    if (n) memcpy(b->data + b->length, data, n);
    b->length += n;
    return 0;
}

static int on_url(llhttp_t *http, const char *data, size_t n) {
    struct Parser *p = http->data;
    return append(p, &p->target, data, n);
}

// The head itself is counted by ms_httpd_feed, everything after it here
static int late(struct Parser *p, size_t n) {
    if (p->state == HEAD) return 0;
    p->head_bytes += n;
    return p->head_bytes > p->head_limit ? refuse(p, 431, "headers too large") : 0;
}

static int on_text(llhttp_t *http, const char *data, size_t n) {
    struct Parser *p = http->data;
    return late(p, n) ? -1 : append(p, &p->fields, data, n);
}

static int on_name_end(llhttp_t *http) {
    struct Parser *p = http->data;
    return late(p, 2) ? -1 : append(p, &p->fields, ": ", 2);
}

static int on_value_end(llhttp_t *http) {
    struct Parser *p = http->data;
    return late(p, 2) ? -1 : append(p, &p->fields, "", 1);
}

static int on_extension(llhttp_t *http, const char *data, size_t n) {
    (void)data;
    return late(http->data, n);
}

static int on_headers(llhttp_t *http) {
    struct Parser *p = http->data;
    http->upgrade = 0; // The server speaks only HTTP/1.1 and may ignore the offer to switch
    p->keep_alive = llhttp_should_keep_alive(http);
    if ((http->flags & F_TRANSFER_ENCODING) && (!(http->flags & F_CHUNKED) || http->http_minor == 0))
        return refuse(p, 400, "unsupported Transfer-Encoding");
    if ((http->flags & F_CONTENT_LENGTH) && p->body_limit >= 0 && http->content_length > (unsigned long long)p->body_limit)
        return refuse(p, 413, "body too large");
    p->state = BODY;
    return HPE_PAUSED;
}

static int on_body(llhttp_t *http, const char *data, size_t n) {
    struct Parser *p = http->data;
    if (p->body_limit >= 0 && (long long)n > p->body_limit - p->body_bytes) return refuse(p, 413, "body too large");
    p->body_bytes += n;
    return append(p, &p->body, data, n);
}

static int on_end(llhttp_t *http) {
    struct Parser *p = http->data;
    p->state = COMPLETE;
    return HPE_PAUSED;
}

static const llhttp_settings_t SETTINGS = {
    .on_url = on_url,
    .on_header_field = on_text, .on_header_field_complete = on_name_end,
    .on_header_value = on_text, .on_header_value_complete = on_value_end,
    .on_chunk_extension_name = on_extension, .on_chunk_extension_value = on_extension,
    .on_headers_complete = on_headers, .on_body = on_body, .on_message_complete = on_end,
};

// Forgets the previous request. The buffers stay: the program has its own copies of the texts
void ms_httpd_reset(struct Parser *p) {
    llhttp_init(&p->http, HTTP_REQUEST, &SETTINGS);
    p->http.data = p;
    p->target.length = p->fields.length = p->body.length = 0;
    p->head_bytes = 0;
    p->body_bytes = 0;
    p->state = HEAD;
    p->keep_alive = p->status = 0;
    p->error = NULL;
}

struct Parser *ms_httpd_parser(int head_limit, long long body_limit) {
    struct Parser *p = GC_malloc(sizeof *p);
    if (!p) return NULL;
    p->head_limit = head_limit > 0 ? head_limit : 0;
    p->body_limit = body_limit;
    ms_httpd_reset(p);
    return p;
}

// Returns how many bytes it took: it stops after the head and after the message. -1: the request is broken
int ms_httpd_feed_bytes(struct Parser *p, const char *data, int n) {
    if (p->state == COMPLETE || p->state == BROKEN) return p->state == COMPLETE ? 0 : -1;
    const int head = p->state == HEAD;
    if (llhttp_get_errno(&p->http) == HPE_PAUSED) llhttp_resume(&p->http);
    llhttp_errno_t code = llhttp_execute(&p->http, data, n);
    int taken = n;
    const char *stop = llhttp_get_error_pos(&p->http);
    if (code != HPE_OK && stop >= data && stop <= data + n) taken = (int)(stop - data);
    if (code != HPE_OK && code != HPE_PAUSED) {
        // The same code also means a missing CR and other garbage around the version
        const char *reason = llhttp_get_error_reason(&p->http);
        if (code == HPE_PAUSED_H2_UPGRADE || (code == HPE_INVALID_VERSION && reason && !strncmp(reason, "Invalid", 7)))
            refuse(p, 505, "unsupported HTTP version");
        refuse(p, 400, "malformed request");
    }
    if (head) {
        p->head_bytes += taken;
        // More important than a syntax error that may be a consequence of a cut
        if (p->head_bytes > p->head_limit) {
            p->status = 0;
            refuse(p, 431, "headers too large");
        }
    }
    if (p->status) {
        p->state = BROKEN;
        return -1;
    }
    return taken;
}

// 0: the head is not complete, 1: body bytes follow, 2: the request is complete, 3: broken
int ms_httpd_state(const struct Parser *p) { return p->state; }

int ms_httpd_number(const struct Parser *p, int what) {
    switch (what) {
        case 0: return p->status;
        case 1: return p->http.http_major;
        case 2: return p->http.http_minor;
        case 3: return p->keep_alive;
        case 4: return (p->http.flags & F_CHUNKED) != 0 || p->http.content_length > 0; // a body follows
        default: return p->head_bytes > 0; // something has arrived
    }
}

const char *ms_httpd_error(const struct Parser *p) { return p->error ? p->error : ""; }
const char *ms_httpd_method_name(const struct Parser *p) { return llhttp_method_name(p->http.method); }

// which: 0 target, 1 fields, 2 body
const char *ms_httpd_bytes(const struct Parser *p, int which, size_t *length) {
    const struct Bytes *b = which == 0 ? &p->target : which == 1 ? &p->fields : &p->body;
    *length = b->length;
    return b->data;
}

void ms_httpd_body_taken(struct Parser *p) { p->body.length = 0; }
