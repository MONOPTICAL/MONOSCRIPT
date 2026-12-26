module mono.std.random_native;

import mono.std.core.abi : MsArray, MsResult, newArray, resultErr, resultOk;

version (Windows)
    private extern(Windows) int BCryptGenRandom(void* algorithm, void* buffer, uint size, uint flags) nothrow @nogc;
else
    private extern(C) ptrdiff_t getrandom(void* buffer, size_t size, uint flags) nothrow @nogc;

// Случайные байты ядра, годятся для ключей и паролей
extern(C) MsResult!(MsArray*)* ms_random_bytes(int count) nothrow @nogc
{
    if (count < 0) return resultErr!(MsArray*)(1, "random: negative number of bytes");
    auto bytes = newArray(1, count, false);
    version (Windows)
    {
        enum USE_SYSTEM_PREFERRED_RNG = 2;
        if (count > 0 && BCryptGenRandom(null, bytes.data, count, USE_SYSTEM_PREFERRED_RNG) != 0)
            return resultErr!(MsArray*)(2, "random: the system gave no random bytes");
    }
    else
    {
        import core.stdc.errno : errno, EINTR;
        // Больше 256 байт за раз сигнал может прервать на середине
        for (size_t done = 0; done < count;)
        {
            const got = getrandom(cast(ubyte*) bytes.data + done, count - done, 0);
            if (got > 0) done += got;
            else if (errno != EINTR) return resultErr!(MsArray*)(2, "random: the system gave no random bytes");
        }
    }
    return resultOk!(MsArray*)(bytes);
}
