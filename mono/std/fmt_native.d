module mono.std.fmt_native;

import mono.std.core.abi : MsPanicContext, stringFromBytes;
import mono.std.core.rt : ms_raise;

// Ровно precision знаков после точки. Округляется точное двоичное значение, ровно половина идёт к чётной цифре.
// 1074 знаков хватает, чтобы выписать любой f64 точно
extern(C) char* ms_fmt_fixed(double value, int precision, MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.stdio : snprintf;

    if (precision < 0 || precision > 1074)
        { ms_raise("fmt.fixed: precision must be from 0 to 1074", 0, panic); return null; }
    if (value != value) return stringFromBytes("nan".ptr, 3, panic); // у nan бывает знак, его не показываем

    char[1 + 309 + 1 + 1074 + 1] buffer = void; // знак, целая часть, точка, дробная, \0
    const int length = snprintf(buffer.ptr, buffer.length, "%.*f", precision, value);
    return stringFromBytes(buffer.ptr, length, panic);
}
