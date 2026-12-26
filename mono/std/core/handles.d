module mono.std.core.handles;

// Номер сокета: один объект на все копии NetSocket. Систему можно попросить закрыть номер только раз,
// и только когда его никто не использует: закрытый номер она сразу отдаёт следующему сокету или файлу.

import mono.std.core.sync;

extern(C) nothrow @nogc
{
    void* GC_malloc(size_t size);
    version (Posix) int shutdown(int fd, int how);
    version (Windows) extern(Windows) int shutdown(size_t socket, int how);
}

struct MsHandle
{
    long fd;
    int users;   // сколько вызовов системы сейчас идёт с этим номером
    bool closed;
    MsMutex lock;
}

extern(C) MsHandle* ms_handle_new(long fd) nothrow @nogc
{
    auto handle = cast(MsHandle*) GC_malloc(MsHandle.sizeof);
    handle.fd = fd;
    msMutexInit(&handle.lock);
    return handle;
}

// Номер для вызова системы или -1, если закрыт. После вызова обязателен ms_handle_leave
extern(C) long ms_handle_enter(MsHandle* handle) nothrow @nogc
{
    if (handle is null) return -1;
    msLock(&handle.lock);
    const long fd = handle.closed ? -1 : handle.fd;
    if (fd != -1) handle.users++;
    msUnlock(&handle.lock);
    return fd;
}

// -1: ещё открыт. -2: закрыт. Иначе номер, который теперь должен закрыть вызвавший
extern(C) long ms_handle_leave(MsHandle* handle) nothrow @nogc
{
    if (handle is null) return -2;
    msLock(&handle.lock);
    if (handle.users > 0) handle.users--;
    long result = handle.closed ? -2 : -1;
    version (Posix) if (handle.closed && handle.users == 0) result = handle.fd;
    msUnlock(&handle.lock);
    return result;
}

// -1: закрыт раньше. -2: закроет последний ms_handle_leave. Иначе номер, который должен закрыть вызвавший
extern(C) long ms_handle_close(MsHandle* handle) nothrow @nogc
{
    if (handle is null) return -1;
    msLock(&handle.lock);
    long result = handle.closed ? -1 : handle.fd;
    if (!handle.closed)
    {
        handle.closed = true;
        // shutdown будит recv и accept в других потоках. В Windows ждущих будит сам closesocket, поэтому там закрываем
        // сразу. shortcut: поток между enter и вызовом системы может успеть взять уже чужой номер, исправит WSAEvent
        version (Posix) if (handle.users > 0)
        {
            shutdown(cast(int) handle.fd, 2);
            result = -2;
        }
        // closesocket под ждущим recv сбросил бы соединение, а после shutdown другая сторона видит обычный конец
        version (Windows) if (handle.users > 0) shutdown(cast(size_t) handle.fd, 1);
    }
    msUnlock(&handle.lock);
    return result;
}
