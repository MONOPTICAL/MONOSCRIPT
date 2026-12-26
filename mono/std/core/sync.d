module mono.std.core.sync;

// Мьютекс, условная переменная и поток для каналов и задач: pthread на POSIX, SRWLOCK и CONDITION_VARIABLE на Windows.
// Обе пары работают из нулевой памяти (SRWLOCK_INIT и PTHREAD_*_INITIALIZER в glibc это нули),
// но init всё равно зовём: на POSIX это не гарантировано стандартом.

version (Windows)
{
    struct MsMutex { void* state; } // SRWLOCK
    struct MsCond { void* state; }  // CONDITION_VARIABLE

    // Свои объявления, а не core.sys.windows: там они за static if на версию Windows, и с -betterC их не видно
    private extern(Windows) nothrow @nogc
    {
        void InitializeSRWLock(MsMutex*);
        void AcquireSRWLockExclusive(MsMutex*);
        void ReleaseSRWLockExclusive(MsMutex*);
        void InitializeConditionVariable(MsCond*);
        int SleepConditionVariableSRW(MsCond*, MsMutex*, uint milliseconds, uint flags);
        void WakeConditionVariable(MsCond*);
        void WakeAllConditionVariable(MsCond*);
        int CloseHandle(void*);
    }
    private enum uint INFINITE = 0xFFFFFFFF;

    // Boehm собран с потоками Win32: поток, созданный мимо него, сборщик не видит и не просматривает его стек
    private alias WinThreadStart = extern(Windows) uint function(void*) nothrow @nogc;
    private extern(C) nothrow @nogc size_t GC_beginthreadex(void* security, uint stackSize,
        WinThreadStart start, void* argument, uint flags, uint* id);

    nothrow @nogc:
    void msMutexInit(MsMutex* m) { InitializeSRWLock(m); }
    void msLock(MsMutex* m) { AcquireSRWLockExclusive(m); }
    void msUnlock(MsMutex* m) { ReleaseSRWLockExclusive(m); }
    void msCondInit(MsCond* c) { InitializeConditionVariable(c); }
    void msWait(MsCond* c, MsMutex* m) { SleepConditionVariableSRW(c, m, INFINITE, 0); }
    // Не дольше стольких миллисекунд, -1: без предела. Проснуться может и раньше, условие проверяет вызвавший
    void msWaitFor(MsCond* c, MsMutex* m, int milliseconds)
    {
        SleepConditionVariableSRW(c, m, milliseconds < 0 ? INFINITE : milliseconds, 0);
    }
    void msSignal(MsCond* c) { WakeConditionVariable(c); }
    void msBroadcast(MsCond* c) { WakeAllConditionVariable(c); }
}
else
{
    import core.sys.posix.pthread;

    struct MsMutex { pthread_mutex_t m; }
    struct MsCond { pthread_cond_t c; }

    private extern(C) nothrow @nogc
    {
        int GC_pthread_create(pthread_t*, const pthread_attr_t*, void* function(void*) nothrow @nogc, void*);
        int GC_pthread_detach(pthread_t);
    }

    nothrow @nogc:
    void msMutexInit(MsMutex* m) { pthread_mutex_init(&m.m, null); }
    void msLock(MsMutex* m) { pthread_mutex_lock(&m.m); }
    void msUnlock(MsMutex* m) { pthread_mutex_unlock(&m.m); }
    void msCondInit(MsCond* c) { pthread_cond_init(&c.c, null); }
    void msWait(MsCond* c, MsMutex* m) { pthread_cond_wait(&c.c, &m.m); }
    // Не дольше стольких миллисекунд, -1: без предела. Проснуться может и раньше, условие проверяет вызвавший
    void msWaitFor(MsCond* c, MsMutex* m, int milliseconds)
    {
        import core.sys.posix.time : clock_gettime, timespec, CLOCK_REALTIME;
        if (milliseconds < 0) return msWait(c, m);
        timespec until; // часы условной переменной по умолчанию. Их перевод сдвинет только одно ожидание
        clock_gettime(CLOCK_REALTIME, &until);
        const long nanos = until.tv_nsec + milliseconds % 1000 * 1_000_000L;
        until.tv_sec += milliseconds / 1000 + nanos / 1_000_000_000;
        until.tv_nsec = nanos % 1_000_000_000;
        pthread_cond_timedwait(&c.c, &m.m, &until);
    }
    void msSignal(MsCond* c) { pthread_cond_signal(&c.c); }
    void msBroadcast(MsCond* c) { pthread_cond_broadcast(&c.c); }
}

alias MsThreadMain = extern(C) void function(void*) nothrow @nogc;

private struct ThreadStart { MsThreadMain main; void* argument; }

// Запускает отсоединённый поток, видимый сборщику. false - поток не создался
bool msStartThread(MsThreadMain main, void* argument) nothrow @nogc
{
    // Параметры идут через блок сборщика: ссылка на него из нового потока держит argument живым
    import mono.std.core.abi : GC_malloc;
    auto start = cast(ThreadStart*) GC_malloc(ThreadStart.sizeof);
    start.main = main;
    start.argument = argument;

    version (Windows)
    {
        const handle = GC_beginthreadex(null, 0, &windowsEntry, start, 0, null);
        if (handle == 0) return false;
        CloseHandle(cast(void*) handle); // результат забирает wait, ждать поток через handle не нужно
        return true;
    }
    else
    {
        pthread_t thread;
        if (GC_pthread_create(&thread, null, &ms_posix_entry, start) != 0) return false;
        GC_pthread_detach(thread);
        return true;
    }
}

version (Windows)
{
    private extern(Windows) uint windowsEntry(void* raw) nothrow @nogc
    {
        auto start = cast(ThreadStart*) raw;
        start.main(start.argument);
        return 0;
    }
}
else
{
    private extern(C) void* ms_posix_entry(void* raw) nothrow @nogc
    {
        auto start = cast(ThreadStart*) raw;
        start.main(start.argument);
        return null;
    }
}
