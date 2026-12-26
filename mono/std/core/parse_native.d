module mono.std.core.parse_native;

import core.stdc.stdlib : strtod, strtof;

extern(C) nothrow @nogc
{
    // Строка уже проверена вызывающим кодом (например, грамматикой JSON): здесь только перевод в число.
    // Слишком большое значение даёт inf, как strtod
    double ms_parse_f64(const char* text) { return strtod(text, null); }

    // Сразу в float: через f64 число округлилось бы дважды и могло уйти на соседнее значение
    float ms_parse_f32(const char* text) { return strtof(text, null); }
}
