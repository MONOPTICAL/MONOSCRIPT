module mono.std.net.http_native;

import core.atomic : atomicLoad, atomicStore;
import mono.std.core.abi : MsArray, MsResult, newArray, resultOk, resultErr, stringFromBytes;
import mono.std.core.sync;
import mono.std.net.connect_native : ms_connect_left;
import core.stdc.string : memcpy;

private struct Transfer;

extern(C) nothrow @nogc:

private
{
    void* GC_malloc(size_t size);
    Transfer* ms_transfer_start(const char* method, const char* url, const char* unixSocket, const(char*)* headers, int count,
        const void* data, int length, int upload, long uploadLength, int streaming, int connectTimeout, long timeout,
        int idleTimeout, int headerLimit, long bodyLimit, const shared(int)* closing, const shared(int)* cancel,
        int* result, const(char)** error);
    int ms_transfer_status(Transfer*);
    void ms_transfer_headers(Transfer*, MsArray* output);
    int ms_transfer_read(Transfer*, void* output, int length);
    int ms_transfer_read_all(Transfer*, MsArray* output);
    int ms_transfer_write(Transfer*, const void* data, int length, int last);
    const(char)* ms_transfer_error(const Transfer*);
    void ms_transfer_free(Transfer*);
}

// One object for all copies of a stream. The lock is held during a wait for the network,
// so close first raises the flag that ends the wait
struct HttpHandle
{
    Transfer* transfer; // null: not started or closed
    shared int closing;
    shared(int)* cancel; // the transfer has a copy in malloc memory, which the collector does not scan
    MsMutex lock;
}

HttpHandle* ms_http_new()
{
    auto handle = cast(HttpHandle*) GC_malloc(HttpHandle.sizeof);
    msMutexInit(&handle.lock);
    return handle;
}

private enum CLOSED = "http: stream closed";

// The C part returns a negative number for an error
private MsResult!int* answer(HttpHandle* handle, int value)
{
    if (value >= 0) return resultOk!int(value);
    if (atomicLoad(handle.closing)) return resultErr!int(6, CLOSED.ptr);
    return resultErr!int(-value, ms_transfer_error(handle.transfer));
}

MsResult!int* ms_http_start(HttpHandle* handle, const char* method, const char* url, const char* unixSocket,
    MsArray* headers, MsArray* data, int upload, long uploadLength, int streaming, int connectTimeout, long deadline, int idleTimeout,
    int headerLimit, long bodyLimit, shared(int)* cancel)
{
    int code;
    const(char)* message;
    if (handle is null || handle.transfer !is null) return resultErr!int(1, "http: invalid request");
    handle.cancel = cancel;
    auto transfer = ms_transfer_start(method, url, unixSocket, cast(const(char*)*) headers.data, headers.length,
        data.data, data.length, upload, uploadLength, streaming, connectTimeout, ms_connect_left(deadline), idleTimeout, headerLimit, bodyLimit,
        &handle.closing, cancel, &code, &message);
    if (transfer is null) return resultErr!int(-code, message);
    handle.transfer = transfer;
    return resultOk!int(0);
}

// Waits for the headers and returns the status
MsResult!int* ms_http_status(HttpHandle* handle)
{
    if (handle is null) return resultErr!int(6, CLOSED.ptr);
    msLock(&handle.lock);
    scope (exit) msUnlock(&handle.lock);
    if (handle.transfer is null) return resultErr!int(6, CLOSED.ptr);
    return answer(handle, ms_transfer_status(handle.transfer));
}

// Header lines known so far. Trailers join them at the end of the body
void ms_http_headers(HttpHandle* handle, MsArray* output)
{
    if (handle is null) return;
    msLock(&handle.lock);
    scope (exit) msUnlock(&handle.lock);
    if (handle.transfer !is null) ms_transfer_headers(handle.transfer, output);
}

// Fills the buffer from the start and returns the number of bytes, 0 at the end of the body
MsResult!int* ms_http_read(HttpHandle* handle, MsArray* buffer)
{
    if (handle is null) return resultErr!int(6, CLOSED.ptr);
    msLock(&handle.lock);
    scope (exit) msUnlock(&handle.lock);
    if (handle.transfer is null) return resultErr!int(6, CLOSED.ptr);
    return answer(handle, ms_transfer_read(handle.transfer, buffer.data, buffer.length));
}

MsResult!int* ms_http_read_all(HttpHandle* handle, MsArray* output)
{
    if (handle is null) return resultErr!int(6, CLOSED.ptr);
    msLock(&handle.lock);
    scope (exit) msUnlock(&handle.lock);
    if (handle.transfer is null) return resultErr!int(6, CLOSED.ptr);
    return answer(handle, ms_transfer_read_all(handle.transfer, output));
}

// last: no more bytes will come
MsResult!int* ms_http_write(HttpHandle* handle, MsArray* data, int last)
{
    if (handle is null) return resultErr!int(6, CLOSED.ptr);
    msLock(&handle.lock);
    scope (exit) msUnlock(&handle.lock);
    if (handle.transfer is null) return resultErr!int(6, CLOSED.ptr);
    return answer(handle, ms_transfer_write(handle.transfer, data.data, data.length, last));
}

void ms_http_close(HttpHandle* handle)
{
    if (handle is null) return;
    atomicStore(handle.closing, 1);
    msLock(&handle.lock);
    auto transfer = handle.transfer;
    handle.transfer = null;
    msUnlock(&handle.lock);
    ms_transfer_free(transfer);
}

// The C part supplies only complete, NUL-delimited fields. Copy them into GC storage
void ms_http_fields(MsArray* headers, const char* fields, size_t size)
{
    int count = 0;
    foreach (i; 0 .. size)
        if (fields[i] == 0) ++count;
    *headers = *newArray((char*).sizeof, count, true);
    auto lines = cast(char**) headers.data;
    size_t start = 0;
    foreach (i; 0 .. size)
        if (fields[i] == 0) {
            *lines++ = stringFromBytes(fields + start, i - start);
            start = i + 1;
        }
}

void ms_http_body(MsArray* output, const void* data, size_t length)
{
    *output = *newArray(1, cast(int) length, false);
    if (length) memcpy(output.data, data, length);
}
