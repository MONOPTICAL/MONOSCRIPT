module mono.std.core.time;
import mono.std.core.abi : newString, stringFromBytes, MsResult, resultOk, resultErr;
import mono.std.core.abi : MsPanicContext;

extern(C) char* ms_current_time(MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.time : time, time_t, tm, localtime, strftime;
    import core.stdc.string : memcpy;
    import mono.std.core.rt : ms_raise;

    char[64] buffer;
    const time_t t = time(null);
    const tm* tm_info = localtime(&t);
    const length = strftime(buffer.ptr, buffer.length, "%Y-%m-%d %H:%M:%S", tm_info);
    if (length == 0)
    {
        ms_raise("ms_current_time: failed to format time", 0, panic);
        return null;
    }
    auto result = newString(length, panic);
    if (result !is null)
        memcpy(result, buffer.ptr, length);
    return result;
}

extern(C) char* ms_current_date(MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.time : time, time_t, tm, localtime, strftime;
    import core.stdc.string : memcpy;
    import mono.std.core.rt : ms_raise;

    char[64] buffer;
    const time_t t = time(null);
    const tm* tm_info = localtime(&t);
    const length = strftime(buffer.ptr, buffer.length, "%Y-%m-%d", tm_info);
    if (length == 0)
    {
        ms_raise("ms_current_date: failed to format date", 0, panic);
        return null;
    }
    auto result = newString(length, panic);
    if (result !is null)
        memcpy(result, buffer.ptr, length);
    return result;
}

extern(C) char* ms_local_time(MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.time : time, time_t, tm, localtime, strftime;
    import core.stdc.string : memcpy;
    import mono.std.core.rt : ms_raise;

    char[64] buffer;
    const time_t t = time(null);
    const tm* tm_info = localtime(&t);
    const length = strftime(buffer.ptr, buffer.length, "%H:%M:%S", tm_info);
    if (length == 0)
    {
        ms_raise("ms_local_time: failed to format time", 0, panic);
        return null;
    }
    auto result = newString(length, panic);
    if (result !is null)
        memcpy(result, buffer.ptr, length);
    return result;
}

extern(C) char* ms_utc_time(MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.time : time, time_t, tm, gmtime, strftime;
    import core.stdc.string : memcpy;
    import mono.std.core.rt : ms_raise;

    char[64] buffer;
    const time_t t = time(null);
    const tm* tm_info = gmtime(&t);
    const length = strftime(buffer.ptr, buffer.length, "%Y-%m-%d %H:%M:%S", tm_info);
    if (length == 0)
    {
        ms_raise("ms_utc_time: failed to format time", 0, panic);
        return null;
    }
    auto result = newString(length, panic);
    if (result !is null)
        memcpy(result, buffer.ptr, length);
    return result;
}

extern(C) void ms_sleep(int seconds, MsPanicContext* panic) nothrow @nogc
{
    import core.sys.posix.unistd : sleep;
    import mono.std.core.rt : ms_raise;

    if (seconds < 0)
    {
        ms_raise("ms_sleep: invalid number of seconds", 0, panic);
        return;
    }
    sleep(seconds);
}