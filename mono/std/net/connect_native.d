module mono.std.net.connect_native;

// Подключение с пределом времени. connect так не умеет: на неблокирующем сокете он возвращается сразу,
// а готовности ждём здесь. Только вызовы системы, адреса и ошибки разбирает socket.ms

version (Windows)
{
    private struct FdSet { uint count; size_t[64] sockets; }
    private struct TimeVal { int seconds, microseconds; }
    private extern(Windows) nothrow @nogc
    {
        int ioctlsocket(size_t fd, int command, uint* argument);
        int select(int ignored, FdSet* read, FdSet* write, FdSet* failed, const TimeVal* timeout);
        int getsockopt(size_t fd, int level, int name, void* value, int* size);
        int WSAGetLastError();
        ulong GetTickCount64();
    }
    private enum TIMED_OUT = 10060; // WSAETIMEDOUT
}
else
{
    import core.stdc.errno : errno, EINTR, EAGAIN;
    import core.sys.posix.fcntl : fcntl, F_GETFL, F_SETFL, O_NONBLOCK;
    import core.sys.posix.poll : poll, pollfd, POLLOUT;
    import core.sys.posix.sys.socket : getsockopt, socklen_t, SOL_SOCKET, SO_ERROR;
    import core.sys.posix.time : clock_gettime, timespec, CLOCK_MONOTONIC;
    private enum TIMED_OUT = EAGAIN; // то же, что даёт истёкший SO_RCVTIMEO: sockets.timedOut знает один код
}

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

extern(C) nothrow @nogc:

// Момент, после которого ждать нельзя. Число имеет смысл только для ms_connect_wait
long ms_connect_deadline(int milliseconds) { return now() + milliseconds; }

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
int ms_connect_wait(long fd, long deadline, int addresses)
{
    const left = deadline - now();
    long share = left / (addresses > 0 ? addresses : 1);
    if (share < 2000) share = left < 2000 ? left : 2000;
    const end = now() + share;

    version (Windows)
    {
        const wait = share > 0 ? share : 0;
        FdSet write, failed; // неудачу Windows сообщает в третьем наборе, а не во втором
        write.count = failed.count = 1;
        write.sockets[0] = failed.sockets[0] = cast(size_t) fd;
        const time = TimeVal(cast(int)(wait / 1000), cast(int)(wait % 1000 * 1000));
        const ready = select(0, null, &write, &failed, &time);
        if (ready < 0) return WSAGetLastError();
        if (ready == 0) return TIMED_OUT;
        int code, size = code.sizeof;
        if (getsockopt(cast(size_t) fd, 0xFFFF, 0x1007, &code, &size) != 0) return WSAGetLastError(); // SO_ERROR
        return code;
    }
    else
    {
        auto entry = pollfd(cast(int) fd, POLLOUT);
        for (;;)
        {
            const rest = end - now();
            const ready = poll(&entry, 1, rest > 0 ? cast(int) rest : 0);
            if (ready > 0) break;
            if (ready == 0) return TIMED_OUT;
            // Сборщик мусора останавливает потоки сигналом, и poll после него сам не продолжается
            if (errno != EINTR) return errno;
        }
        int code;
        socklen_t size = code.sizeof;
        if (getsockopt(cast(int) fd, SOL_SOCKET, SO_ERROR, &code, &size) != 0) return errno;
        return code;
    }
}
