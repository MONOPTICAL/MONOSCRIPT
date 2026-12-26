module mono.std.core.os_native;

import mono.std.core.abi;
import mono.std.core.bytes_native : validUtf8;
import mono.std.core.rt : CODE;
import core.stdc.string : strchr, strlen;

version (Windows)
{
    import core.sys.windows.windows : ERROR_ENVVAR_NOT_FOUND, GetEnvironmentVariableW, GetLastError,
        MultiByteToWideChar, SetLastError, WideCharToMultiByte;
}
else
    import core.stdc.stdlib : getenv;

extern(C) nothrow @nogc:

private MsResult!(char*)* absent() { return resultErr!(char*)(CODE.NOT_FOUND, "env: no such variable"); }
private MsResult!(char*)* broken() { return resultErr!(char*)(CODE.OUT_OF_RANGE, "env: value is not valid UTF-8"); }
private MsResult!(char*)* invalid() { return resultErr!(char*)(CODE.INVALID, "env: invalid name"); }

// os.env. NOT_FOUND means that the variable is not set, os.ms turns it into an empty Option. Messages never contain the value
MsResult!(char*)* ms_os_env(const(char)* name)
{
    if (!*name || strchr(name, '=')) return invalid();
    version (Windows)
    {
        // 65001 is UTF-8, 8 and 128 refuse broken text instead of replacing it
        const int nameLength = MultiByteToWideChar(65001, 8, name, -1, null, 0);
        if (nameLength <= 0) return invalid();
        auto wideName = cast(wchar*) ms_alloc_atomic(cast(size_t) nameLength * wchar.sizeof);
        MultiByteToWideChar(65001, 8, name, -1, wideName, nameLength);
        uint room = 256;
        while (true)
        {
            auto value = cast(wchar*) ms_alloc_atomic(cast(size_t) room * wchar.sizeof);
            SetLastError(0); // the call does not reset it for an empty value
            const uint length = GetEnvironmentVariableW(wideName, value, room);
            if (length == 0)
            {
                if (GetLastError() == 0) return resultOk!(char*)(stringFromCString(""));
                if (GetLastError() == ERROR_ENVVAR_NOT_FOUND) return absent();
                return resultErr!(char*)(CODE.OUT_OF_RANGE, "env: cannot read the variable");
            }
            if (length >= room) // the size that is needed, with the zero at the end
            {
                room = length + 1;
                continue;
            }
            const int size = WideCharToMultiByte(65001, 128, value, cast(int) length, null, 0, null, null);
            if (size <= 0) return broken();
            auto text = newString(size);
            WideCharToMultiByte(65001, 128, value, cast(int) length, text, size, null, null);
            return resultOk!(char*)(text);
        }
    }
    else
    {
        const(char)* value = getenv(name);
        if (value is null) return absent();
        const size_t length = strlen(value);
        if (validUtf8(cast(const(ubyte)*) value, length) != length) return broken();
        return resultOk!(char*)(stringFromBytes(value, length));
    }
}
