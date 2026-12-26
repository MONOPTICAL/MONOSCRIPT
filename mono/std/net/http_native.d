module mono.std.net.http_native;

import mono.std.core.abi : MsArray, MsResult, newArray, resultOk, resultErr, stringFromBytes;
import core.stdc.string : memcpy;

extern(C) nothrow @nogc:
private int ms_http_transfer(const char* method, const char* url, const(char*)* headers,
    int count, const void* data, int length, MsArray* outHeaders, MsArray* outBody, const(char)** error);

// The C callback supplies only complete, NUL-delimited fields. Copy them and the
// binary body into GC storage before curl's transfer buffers are released.
void ms_http_store(MsArray* headers, MsArray* body, const char* fields, size_t size,
                   const void* data, size_t length)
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

    *body = *newArray(1, cast(int) length, false);
    if (length) memcpy(body.data, data, length);
}

MsResult!int* ms_http_request(const char* method, const char* url, MsArray* headers,
                             MsArray* data, MsArray* outHeaders, MsArray* outBody)
{
    const(char)* message;
    int status = ms_http_transfer(method, url, cast(const(char*)*) headers.data, headers.length,
                                  data.data, data.length, outHeaders, outBody, &message);
    if (status < 0) return resultErr!int(-status, message);
    return resultOk!int(status);
}
