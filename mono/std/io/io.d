module mono.std.io.io;

import core.stdc.stdio : FILE, stdin;
import mono.std.core.abi : GC_malloc_atomic, stringFromBytes, MsPanicContext, MsResult, resultOk, resultErr;
import mono.std.core.rt : CODE;

extern(C) void echo(const char* str) nothrow
{
    import core.stdc.stdio : printf;

    printf("%s\n", str);
}

extern(C) void print(const char* str) nothrow
{
    import core.stdc.stdio : printf;

    printf("%s", str);
}

extern(C) void eecho(const char* str) nothrow
{
    import core.stdc.stdio : fprintf, stderr;

    fprintf(stderr, "%s\n", str);
}

enum size_t MAX_LINE = 64 * 1024;

// Строка без перевода строки. Конец ввода до первого символа это ошибка CODE.EOF,
// иначе цикл по input() не узнал бы, что ввод кончился. Последняя строка без \n читается как обычная
MsResult!(char*)* readline(FILE* file, MsPanicContext* panic) nothrow @nogc
{
    import core.stdc.stdio : fgetc, ungetc, EOF;
    import core.stdc.string : memchr, memcpy;

    size_t capacity = 64;
    size_t length = 0;
    char* buffer = cast(char*) GC_malloc_atomic(capacity);

    int c;
    while (true)
    {
        c = fgetc(file);
        if (c == EOF || c == '\n')
            break;
        if (c == '\r')
        {
            int next = fgetc(file);
            if (next != '\n' && next != EOF)
                ungetc(next, file);
            break;
        }
        if (length + 1 >= capacity)
        {
            if (capacity * 2 > MAX_LINE)
            {
                // Хвост слишком длинной строки дочитываем, иначе его получил бы следующий input()
                while (c != EOF && c != '\n') c = fgetc(file);
                return resultErr!(char*)(CODE.OUT_OF_RANGE, "input line is too long");
            }
            capacity *= 2;
            char* grown = cast(char*) GC_malloc_atomic(capacity);
            memcpy(grown, buffer, length);
            buffer = grown;
        }
        buffer[length++] = cast(char) c;
    }

    if (c == EOF && length == 0)
        return resultErr!(char*)(CODE.EOF, "end of input");
    if (length > 0 && memchr(buffer, 0, length) !is null)
        return resultErr!(char*)(CODE.INVALID, "input contains a NUL byte"); // Строка прочитана, следующий input() возьмёт новую
    buffer[length] = 0;
    return resultOk!(char*)(stringFromBytes(buffer, length, panic));
}

/*
Надо будет сделать перегрузку на readlineMax потому что ясен красен 64КБ не хватит для некоторых операций
*/

extern(C) MsResult!(char*)* input(MsPanicContext* panic) nothrow
{
    return readline(stdin, panic);
}
