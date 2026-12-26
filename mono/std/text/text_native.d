module mono.std.text.text_native;

import mono.std.core.abi : MsPanicContext, newString, stringFromCString;
import mono.std.core.bytes_native : validUtf8;
import mono.std.core.rt : ms_raise, ms_str_len;

// Таблицы Unicode из utf8proc: third_party/README.md говорит, как их обновить
private extern(C) nothrow @nogc
{
    const(char)* utf8proc_unicode_version();
    ptrdiff_t utf8proc_iterate(const(ubyte)* text, ptrdiff_t length, int* point);
    ptrdiff_t utf8proc_encode_char(int point, ubyte* output);
    int utf8proc_tolower(int point);
    int utf8proc_toupper(int point);
    ptrdiff_t utf8proc_map(const(ubyte)* text, ptrdiff_t length, ubyte** output, uint options);
}

private enum { STABLE = 2, COMPAT = 4, COMPOSE = 8, DECOMPOSE = 16, CASEFOLD = 1024 } // utf8proc_option_t

extern(C) nothrow @nogc:

// Номер первого байта, с которого строка перестаёт быть правильным UTF-8, или -1
int ms_utf8_error(const char* text)
{
    const size_t length = ms_str_len(text);
    const size_t valid = validUtf8(cast(const(ubyte)*) text, length);
    return valid == length ? -1 : cast(int) valid;
}

char* ms_unicode_version(MsPanicContext* panic)
{
    return stringFromCString(utf8proc_unicode_version());
}

// form: 0 lower, 1 upper, 2 fold, 3 NFC, 4 NFD, 5 NFKC, 6 NFKD. Строка обязана быть правильным UTF-8
char* ms_unicode_map(const char* text, int form, MsPanicContext* panic)
{
    import core.stdc.stdlib : free, malloc;
    import core.stdc.string : memcpy;

    const size_t length = ms_str_len(text);
    auto source = cast(const(ubyte)*) text;
    ubyte* output;
    ptrdiff_t size = 0;
    if (form < 2)
    {
        // Символ из двух байт в другом регистре бывает из трёх, а длиннее четырёх не бывает: на байт хватает двух
        output = cast(ubyte*) malloc(length * 2 + 4);
        if (output is null) { ms_raise("unicode: out of memory", 0, panic); return null; }
        for (size_t i = 0; i < length;)
        {
            int point;
            const step = utf8proc_iterate(source + i, length - i, &point);
            if (step <= 0) { size = -1; break; }
            i += step;
            size += utf8proc_encode_char(form == 0 ? utf8proc_tolower(point) : utf8proc_toupper(point), output + size);
        }
    }
    else
    {
        static immutable uint[5] options = [CASEFOLD, STABLE | COMPOSE, STABLE | DECOMPOSE,
                                            STABLE | COMPOSE | COMPAT, STABLE | DECOMPOSE | COMPAT];
        size = utf8proc_map(source, length, &output, options[form - 2]);
    }
    scope(exit) free(output);
    if (size < 0) { ms_raise("unicode: text is not UTF-8 or too long", 0, panic); return null; }
    auto result = newString(size, panic);
    if (result !is null && size > 0) memcpy(result, output, size);
    return result;
}
