module mono.std.core.parse_native;

import core.stdc.stdlib : strtod;

extern(C) nothrow @nogc
{
    // Строка уже проверена вызывающим кодом (например, грамматикой JSON): здесь только перевод в число.
    // Слишком большое значение даёт inf, как strtod
    double ms_parse_f64(const char* text) { return strtod(text, null); }
}
