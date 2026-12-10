module mono.std.core.fs;

import core.stdc.stdio : FILE, fopen, fclose, fread, fwrite, ferror, snprintf;
import core.stdc.stdlib : malloc, realloc, free;
import core.stdc.string : memchr, strerror;
import core.stdc.errno : errno, ENOENT, EACCES, EPERM, EISDIR;
import mono.std.core.abi : stringFromBytes, MsResult, MsResultVoid, MsPanicContext,
                           resultOk, resultErr, resultVoidOk, resultVoidErr;
import mono.std.core.rt : CODE, ms_str_len;

// Код ошибки по errno: нет файла 3, нет доступа 4, остальное 6
private int codeOf(int error) nothrow @nogc
{
    if (error == ENOENT) return CODE.NOT_FOUND;
    if (error == EACCES || error == EPERM) return CODE.PERMISSION_DENIED;
    return CODE.IO_ERROR;
}

version (Windows)
{
    private extern(Windows) nothrow @nogc uint GetFileAttributesA(const(char)* path);

    private bool isDirectory(const char* path) nothrow @nogc
    {
        const attributes = GetFileAttributesA(path);
        return attributes != 0xFFFFFFFF && (attributes & 0x10) != 0; // INVALID_FILE_ATTRIBUTES, FILE_ATTRIBUTE_DIRECTORY
    }
}

// "readFile: cannot open 'a.txt': No such file or directory". resultErr копирует сообщение
private const(char)* describe(char[] buffer, const(char)* operation, const(char)* action, const(char)* path, int error) nothrow @nogc
{
    snprintf(buffer.ptr, buffer.length, "%s: cannot %s '%s': %s", operation, action, path, strerror(error));
    return buffer.ptr;
}

// Весь файл строкой. Читаем кусками до EOF, а не по размеру из ftell: так работают и pipe, и /proc.
// Файл с нулевым байтом - ошибка 1: строка языка его не хранит
extern(C) MsResult!(char*)* readFile(const char* path, MsPanicContext* panic) nothrow @nogc
{
    char[512] message;
    FILE* file = fopen(path, "rb");
    if (!file) {
        int error = errno;
        const(char)* action = "open";
        // Linux открывает каталог и падает на чтении (EISDIR), Windows не даёт открыть (EACCES).
        // Сводим к одному: каталог вместо файла везде код 6 и тот же текст
        version (Windows) if (error == EACCES && isDirectory(path)) { error = EISDIR; action = "read"; }
        return resultErr!(char*)(codeOf(error), describe(message, "readFile", action, path, error));
    }

    size_t capacity = 4096, length = 0;
    char* buffer = cast(char*) malloc(capacity);
    if (!buffer) { fclose(file); return resultErr!(char*)(CODE.IO_ERROR, "readFile: out of memory"); }
    while (true) {
        if (length == capacity) {
            capacity *= 2;
            char* grown = cast(char*) realloc(buffer, capacity);
            if (!grown) { free(buffer); fclose(file); return resultErr!(char*)(CODE.IO_ERROR, "readFile: out of memory"); }
            buffer = grown;
        }
        const size_t got = fread(buffer + length, 1, capacity - length, file);
        length += got;
        if (got == 0) break;
    }
    if (ferror(file)) {
        const int error = errno;
        free(buffer);
        fclose(file);
        return resultErr!(char*)(codeOf(error), describe(message, "readFile", "read", path, error));
    }
    fclose(file);

    if (length > int.max) {
        free(buffer);
        return resultErr!(char*)(CODE.OUT_OF_RANGE, "readFile: file is larger than 2 GB");
    }
    if (length > 0 && memchr(buffer, 0, length) !is null) {
        free(buffer);
        snprintf(message.ptr, message.length, "readFile: '%s' contains a NUL byte, binary files are not supported", path);
        return resultErr!(char*)(CODE.INVALID, message.ptr);
    }
    char* result = stringFromBytes(buffer, length, panic);
    free(buffer);
    if (result is null) return null; // паника уже в контексте
    return resultOk!(char*)(result);
}

// Запись строки целиком: длина берётся из заголовка строки, ошибка fclose (сброс буфера) тоже ошибка
private MsResultVoid* put(const char* path, const char* content, const(char)* mode, const(char)* operation) nothrow @nogc
{
    char[512] message;
    FILE* file = fopen(path, mode);
    if (!file) {
        const int error = errno;
        return resultVoidErr(codeOf(error), describe(message, operation, "open", path, error));
    }
    const size_t length = ms_str_len(content);
    const size_t written = fwrite(content, 1, length, file);
    const int writeError = written == length ? 0 : errno;
    const bool closed = fclose(file) == 0;
    if (writeError != 0 || !closed) {
        const int error = writeError != 0 ? writeError : errno;
        return resultVoidErr(codeOf(error), describe(message, operation, "write", path, error));
    }
    return resultVoidOk();
}

// Создаёт файл или заменяет его содержимое
extern(C) MsResultVoid* writeFile(const char* path, const char* content) nothrow @nogc
{
    return put(path, content, "wb", "writeFile");
}

// Дописывает в конец, создаёт файл, если его нет
extern(C) MsResultVoid* appendFile(const char* path, const char* content) nothrow @nogc
{
    return put(path, content, "ab", "appendFile");
}
