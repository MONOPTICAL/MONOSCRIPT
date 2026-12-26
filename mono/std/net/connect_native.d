module mono.std.net.connect_native;

// Поиск имени и подключение с пределом времени и отменой. Сами по себе getaddrinfo и connect этого не умеют.
// Только вызовы системы, адреса и ошибки разбирает socket.ms

import core.atomic : atomicLoad, atomicStore;
import core.stdc.stdlib : calloc, free;
import core.stdc.string : memcpy, strlen;
import mono.std.core.sync;

extern(C) nothrow @nogc void* GC_malloc_atomic(size_t size);

version (Windows)
{
    private struct FdSet { uint count; size_t[64] sockets; }
    private struct TimeVal { int seconds, microseconds; }
    private struct Info
    {
        int flags, family, kind, protocol;
        size_t length;
        char* canonical;
        void* address;
        Info* next;
    }
    private extern(Windows) nothrow @nogc
    {
        int WSAStartup(ushort version_, void* info);
        int WSACleanup();
        int inet_pton(int family, const char* text, void* output);
        int ioctlsocket(size_t fd, int command, uint* argument);
        int select(int ignored, FdSet* read, FdSet* write, FdSet* failed, const TimeVal* timeout);
        int getsockopt(size_t fd, int level, int name, void* value, int* size);
        int WSAGetLastError();
        ulong GetTickCount64();
        int getaddrinfo(const char* host, const char* service, const Info* hints, Info** output);
        void freeaddrinfo(Info* list);
        void* CreateThread(void* security, size_t stack, void* start, void* argument, uint flags, uint* id);
        int CloseHandle(void*);
    }
    private enum TIMED_OUT = 10060; // WSAETIMEDOUT
    private enum CANCELED = 10103;  // WSAECANCELLED
    private enum FAMILY6 = 23, MAPPED = 0x900, NUMERIC = 4; // AI_V4MAPPED | AI_ALL, AI_NUMERICHOST
}
else
{
    import core.stdc.errno : errno, EINTR, EAGAIN, ECANCELED;
    import core.sys.posix.fcntl : fcntl, F_GETFL, F_SETFL, O_NONBLOCK;
    import core.sys.posix.poll : poll, pollfd, POLLOUT;
    import core.sys.posix.pthread;
    import core.sys.posix.sys.socket : getsockopt, socklen_t, SOL_SOCKET, SO_ERROR;
    import core.sys.posix.time : clock_gettime, timespec, CLOCK_MONOTONIC;
    private struct Info
    {
        int flags, family, kind, protocol;
        uint length;
        void* address;
        char* canonical;
        Info* next;
    }
    private extern(C) nothrow @nogc
    {
        int getaddrinfo(const char* host, const char* service, const Info* hints, Info** output);
        void freeaddrinfo(Info* list);
    }
    private enum TIMED_OUT = EAGAIN; // то же, что даёт истёкший SO_RCVTIMEO: sockets.timedOut знает один код
    private enum CANCELED = ECANCELED;
    private enum FAMILY6 = 10, MAPPED = 0x18, NUMERIC = 4;
}

private enum SLICE = 20; // отмену замечаем не позже, чем через столько миллисекунд

private long now() nothrow @nogc
{
    version (Windows) return cast(long) GetTickCount64();
    else
    {
        timespec time;
        clock_gettime(CLOCK_MONOTONIC, &time);
        return time.tv_sec * 1000L + time.tv_nsec / 1_000_000;
    }
}

// Сколько ждать за один раз: до end (0: без предела) и не дольше SLICE, если ждущего могут отменить. -1: сколько угодно
private int pause(long end, const shared(int)* cancel) nothrow @nogc
{
    long rest = end == 0 ? -1 : end - now();
    if (end != 0 && rest < 0) rest = 0;
    if (cancel !is null && (rest < 0 || rest > SLICE)) rest = SLICE;
    return rest > int.max ? int.max : cast(int) rest;
}

private bool passed(long end) nothrow @nogc { return end != 0 && now() >= end; }
private bool canceled(const shared(int)* cancel) nothrow @nogc { return cancel !is null && atomicLoad(*cancel) != 0; }

// Поиск имени идёт в своём потоке: прервать getaddrinfo нельзя, можно только перестать ждать. Поэтому память не из
// сборщика и общая на двоих, освобождает её последний. Поток сборщику не виден: языковых объектов он не трогает
private struct Lookup
{
    MsMutex lock;
    MsCond finished;
    bool done;
    int owners;
    int code;
    Info hints;
    Info* list, next;
    char* host;
    char[12] service;
}

private void work(Lookup* search) nothrow @nogc
{
    Info* list;
    version (Windows)
    {
        // Поиск бывает и до первого сокета, и после закрытия последнего, а без WSAStartup он не работает
        ulong[64] info; // WSADATA
        int code = WSAStartup(514, info.ptr);
        if (code == 0)
        {
            code = getaddrinfo(search.host, search.service.ptr, &search.hints, &list);
            WSACleanup();
        }
    }
    else int code = getaddrinfo(search.host, search.service.ptr, &search.hints, &list);
    version (Posix) if (code == -11) code = errno; // EAI_SYSTEM: настоящая причина в errno
    msLock(&search.lock);
    search.code = code;
    search.list = search.next = code == 0 ? list : null;
    search.done = true;
    msSignal(&search.finished);
    msUnlock(&search.lock);
}

version (Windows) private extern(Windows) uint lookupThread(void* raw) nothrow @nogc
{
    work(cast(Lookup*) raw);
    ms_lookup_free(cast(Lookup*) raw);
    return 0;
}
else private extern(C) void* lookupThread(void* raw) nothrow @nogc
{
    work(cast(Lookup*) raw);
    ms_lookup_free(cast(Lookup*) raw);
    return null;
}

private bool startThread(Lookup* search) nothrow @nogc
{
    version (Windows)
    {
        auto thread = CreateThread(null, 0, &lookupThread, search, 0, null);
        if (thread is null) return false;
        CloseHandle(thread);
        return true;
    }
    else
    {
        pthread_t thread;
        if (pthread_create(&thread, null, &lookupThread, search) != 0) return false;
        pthread_detach(thread);
        return true;
    }
}

extern(C) nothrow @nogc:

// Флаг отмены, один на все копии NetCancel. Память держит сборщик
shared(int)* ms_cancel_new()
{
    auto flag = cast(shared(int)*) GC_malloc_atomic(int.sizeof);
    atomicStore(*flag, 0);
    return flag;
}

void ms_cancel_set(shared(int)* flag) { if (flag !is null) atomicStore(*flag, 1); }

int ms_cancel_get(shared(int)* flag) { return canceled(flag); }

// numeric: host должен быть готовым адресом, в DNS не ходить. null: нет памяти
Lookup* ms_lookup_new(const char* host, int port, int kind, int numeric)
{
    auto search = cast(Lookup*) calloc(1, Lookup.sizeof);
    if (search is null) return null;
    const size = strlen(host) + 1;
    enum PREFIX = "::ffff:";
    int skip = 0;
    // Windows сама не переводит готовый IPv4: 0.0.0.0 не находит, а с AI_NUMERICHOST не находит ни одного
    version (Windows)
    {
        uint ip;
        if (inet_pton(2, host, &ip) == 1) skip = PREFIX.length;
    }
    search.host = cast(char*) calloc(1, skip + size);
    if (search.host is null) { free(search); return null; }
    memcpy(search.host, PREFIX.ptr, skip);
    memcpy(search.host + skip, host, size);
    // Порт в цифрах, строку заканчивает ноль из calloc
    int digits = 1;
    for (int rest = port; rest >= 10; rest /= 10) ++digits;
    for (int i = digits - 1, rest = port; i >= 0; --i, rest /= 10) search.service[i] = cast(char)('0' + rest % 10);
    // Один запрос на оба семейства: IPv4 приходит как ::ffff:1.2.3.4, и у всех адресов один размер
    search.hints.family = FAMILY6;
    search.hints.kind = kind;
    search.hints.flags = MAPPED | (numeric ? NUMERIC : 0);
    search.owners = 1;
    msMutexInit(&search.lock);
    msCondInit(&search.finished);
    return search;
}

// 0 или код ошибки. Без срока и отмены ищет прямо здесь, без второго потока
int ms_lookup_run(Lookup* search, long deadline, const shared(int)* cancel)
{
    if (search is null) return 12; // ENOMEM
    if (deadline == 0 && cancel is null) { work(search); return search.code; }
    if (canceled(cancel)) return CANCELED;
    search.owners = 2;
    if (!startThread(search)) { search.owners = 1; return 12; }
    msLock(&search.lock);
    scope (exit) msUnlock(&search.lock);
    while (!search.done)
    {
        if (canceled(cancel)) return CANCELED;
        if (passed(deadline)) return TIMED_OUT;
        msWaitFor(&search.finished, &search.lock, pause(deadline, cancel));
    }
    return search.code;
}

// Следующий адрес: 1, или 0, если больше нет. size это место в output
int ms_lookup_next(Lookup* search, void* output, uint size)
{
    while (search !is null && search.next !is null)
    {
        auto entry = search.next;
        search.next = entry.next;
        if (entry.address is null || entry.length != 28 || size < 28) continue;
        memcpy(output, entry.address, 28);
        return 1;
    }
    return 0;
}

void ms_lookup_free(Lookup* search)
{
    if (search is null) return;
    msLock(&search.lock);
    const last = --search.owners == 0;
    msUnlock(&search.lock);
    if (!last) return;
    if (search.list !is null) freeaddrinfo(search.list);
    free(search.host);
    free(search);
}

// Момент, после которого ждать нельзя, или 0: предела нет. Число имеет смысл только для функций этого файла
long ms_connect_deadline(int milliseconds) { return milliseconds > 0 ? now() + milliseconds : 0; }

// Сколько миллисекунд осталось до срока: 0, если предела нет, -1, если срок прошёл
long ms_connect_left(long deadline)
{
    if (deadline == 0) return 0;
    const left = deadline - now();
    return left > 0 ? left : -1;
}

// 0 или -1, код ошибки как у остальных вызовов сокетов
int ms_socket_blocking(long fd, int blocking)
{
    version (Windows)
    {
        uint nonblocking = !blocking;
        return ioctlsocket(cast(size_t) fd, 0x8004667E, &nonblocking); // FIONBIO
    }
    else
    {
        const flags = fcntl(cast(int) fd, F_GETFL);
        if (flags < 0) return -1;
        return fcntl(cast(int) fd, F_SETFL, blocking ? flags & ~O_NONBLOCK : flags | O_NONBLOCK) < 0 ? -1 : 0;
    }
}

// Ждёт конца начатого connect: 0 или код ошибки. addresses: сколько адресов осталось вместе с этим.
// Остаток времени делится между ними, чтобы один молчащий адрес не съел всё, но каждому даём хотя бы 2 секунды
int ms_connect_wait(long fd, long deadline, int addresses, const shared(int)* cancel)
{
    long end = 0;
    if (deadline != 0)
    {
        const left = deadline - now();
        long share = left / (addresses > 0 ? addresses : 1);
        if (share < 2000) share = left < 2000 ? left : 2000;
        end = now() + (share > 0 ? share : 0);
    }
    for (;;)
    {
        if (canceled(cancel)) return CANCELED;
        const wait = pause(end, cancel);
        version (Windows)
        {
            FdSet write, failed; // неудачу Windows сообщает в третьем наборе, а не во втором
            write.count = failed.count = 1;
            write.sockets[0] = failed.sockets[0] = cast(size_t) fd;
            const time = TimeVal(wait / 1000, wait % 1000 * 1000);
            const ready = select(0, null, &write, &failed, wait < 0 ? null : &time);
            if (ready < 0) return WSAGetLastError();
        }
        else
        {
            auto entry = pollfd(cast(int) fd, POLLOUT);
            const ready = poll(&entry, 1, wait);
            // Сборщик мусора останавливает потоки сигналом, и poll после него сам не продолжается
            if (ready < 0 && errno != EINTR) return errno;
        }
        if (ready > 0) break;
        if (passed(end)) return TIMED_OUT;
    }
    int code;
    version (Windows)
    {
        int size = code.sizeof;
        if (getsockopt(cast(size_t) fd, 0xFFFF, 0x1007, &code, &size) != 0) return WSAGetLastError(); // SO_ERROR
    }
    else
    {
        socklen_t size = code.sizeof;
        if (getsockopt(cast(int) fd, SOL_SOCKET, SO_ERROR, &code, &size) != 0) return errno;
    }
    return code;
}
