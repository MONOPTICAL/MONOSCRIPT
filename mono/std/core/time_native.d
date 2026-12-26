module mono.std.core.time_native;

// Часы и сон, всё в наносекундах. long хватает на 292 года в обе стороны от 1970
extern(C) nothrow @nogc:

version (Windows)
{
    private extern(Windows)
    {
        void GetSystemTimePreciseAsFileTime(ulong* output);
        int QueryPerformanceCounter(long* output);
        int QueryPerformanceFrequency(long* output);
        void Sleep(uint milliseconds);
    }

    long ms_time_wall()
    {
        ulong ticks; // по 100 нс с 1601 года
        GetSystemTimePreciseAsFileTime(&ticks);
        return (cast(long) ticks - 116_444_736_000_000_000) * 100;
    }

    long ms_time_monotonic()
    {
        long frequency, count; // начиная с Windows XP эти вызовы не ошибаются
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&count);
        // По частям: count * 1e9 не помещается в long уже через несколько минут работы системы
        return count / frequency * 1_000_000_000 + count % frequency * 1_000_000_000 / frequency;
    }

    void ms_time_sleep(long nanos)
    {
        long rest = nanos / 1_000_000 + (nanos % 1_000_000 != 0);
        for (; rest > 4_000_000_000; rest -= 4_000_000_000) Sleep(4_000_000_000u); // uint.max для Sleep это вечность
        Sleep(cast(uint) rest);
    }
}
else
{
    import core.sys.posix.time : clock_gettime, timespec, CLOCK_REALTIME, CLOCK_MONOTONIC;
    import core.stdc.errno : EINTR;

    private int clock_nanosleep(int clock, int flags, const timespec* request, timespec* remaining);

    // extern(D): под именем из extern(C) она подменила бы одноимённую функцию libc во всей программе
    private extern(D) long clockNanos(int clock)
    {
        timespec now; // обе clock_gettime не ошибаются: часы есть в любом Linux
        clock_gettime(clock, &now);
        return now.tv_sec * 1_000_000_000L + now.tv_nsec;
    }

    long ms_time_wall() { return clockNanos(CLOCK_REALTIME); }

    long ms_time_monotonic() { return clockNanos(CLOCK_MONOTONIC); }

    void ms_time_sleep(long nanos)
    {
        auto rest = timespec(nanos / 1_000_000_000, nanos % 1_000_000_000);
        while (clock_nanosleep(CLOCK_MONOTONIC, 0, &rest, &rest) == EINTR) {} // разбудил сигнал: доспать остаток
    }
}
