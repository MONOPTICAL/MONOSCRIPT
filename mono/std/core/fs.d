module mono.std.core.fs;

import core.stdc.stdio : FILE, fclose, fread, fwrite, ferror, snprintf;
import core.stdc.stdlib : malloc, realloc, free;
import core.stdc.string : memchr, memcpy, strlen, strcmp, strerror;
import core.stdc.errno : errno, ENOENT, EACCES, EPERM, EISDIR, ENOTDIR, EEXIST, ENOSPC, ENOTEMPTY, EINVAL, EIO, ENOMEM;
import core.atomic : atomicOp;
import mono.std.core.abi : MsArray, newArray, stringFromBytes, stringFromCString, MsResult,
    MsResultVoid, MsPanicContext, resultOk, resultErr, resultVoidOk, resultVoidErr;
import mono.std.core.rt : CODE, ms_str_len, ms_array_reserve;

nothrow @nogc:

private shared uint temporaryNumber;

extern(C) bool ms_fs_windows()
{
    version (Windows) return true;
    else return false;
}

private int codeOf(int error)
{
    switch (error) {
        case ENOENT: return CODE.NOT_FOUND;
        case EACCES, EPERM: return CODE.PERMISSION_DENIED;
        case EEXIST: return CODE.ALREADY_EXISTS;
        case ENOTDIR: return CODE.NOT_DIRECTORY;
        case EISDIR: return CODE.IS_DIRECTORY;
        case ENOTEMPTY: return CODE.DIRECTORY_NOT_EMPTY;
        case ENOSPC: return CODE.NO_SPACE;
        case EINVAL: return CODE.INVALID;
        default: return CODE.IO_ERROR;
    }
}

private const(char)* describe(char[] buf, const(char)* op, const(char)* action, const(char)* path, int e)
{
    snprintf(buf.ptr, buf.length, "%s: cannot %s '%s': %s", op, action, path, strerror(e));
    return buf.ptr;
}

private MsResultVoid* failure(const(char)* op, const(char)* path, int e)
{
    char[512] msg;
    snprintf(msg.ptr, msg.length, "%s: '%s': %s", op, path, strerror(e));
    return resultVoidErr(codeOf(e), msg.ptr);
}

version (Windows) {
    import mono.std.core.abi : ms_alloc_atomic;
    import core.sys.windows.windows : GetLastError, GetFileAttributesExW, GET_FILEEX_INFO_LEVELS,
        WIN32_FILE_ATTRIBUTE_DATA, WIN32_FIND_DATAW, FindFirstFileW, FindNextFileW, FindClose,
        INVALID_HANDLE_VALUE, MultiByteToWideChar, WideCharToMultiByte, FILETIME, MoveFileExW,
        DeleteFileW, RemoveDirectoryW, CreateDirectoryW, FILE_ATTRIBUTE_DIRECTORY,
        FILE_ATTRIBUTE_REPARSE_POINT, MOVEFILE_REPLACE_EXISTING;
    private extern(C) FILE* _wfopen(const(wchar)*, const(wchar)*);

    private int winError(uint e)
    {
        switch (e) {
            case 2, 3: return ENOENT;
            case 5, 32: return EACCES;
            case 80, 183: return EEXIST;
            case 87, 123: return EINVAL;
            case 112: return ENOSPC;
            case 145: return ENOTEMPTY;
            case 267: return ENOTDIR;
            default: return EIO;
        }
    }

    // Win32 принимает UTF-16. Для шаблона поиска оставляем место под разделитель и *.
    private wchar* wide(const(char)* p, bool pattern = false)
    {
        int n = MultiByteToWideChar(65001, 8, p, -1, null, 0);
        if (n <= 0) { errno = EINVAL; return null; }
        auto w = cast(wchar*)ms_alloc_atomic((cast(size_t)n + 2) * wchar.sizeof);
        if (!MultiByteToWideChar(65001, 8, p, -1, w, n)) { errno = EINVAL; return null; }
        if (pattern) {
            --n;
            if (n && w[n-1] != '/' && w[n-1] != '\\' && w[n-1] != ':') w[n++] = '\\';
            w[n++] = '*';
            w[n] = 0;
        }
        return w;
    }

    private FILE* openFile(const(char)* p, const(char)* mode)
    {
        auto w = wide(p);
        if (!w) return null;
        wchar[5] m = 0;
        for (int i = 0; mode[i]; ++i) m[i] = mode[i];
        return _wfopen(w, m.ptr);
    }

    private long seconds(FILETIME t)
    {
        ulong ticks = (cast(ulong)t.dwHighDateTime << 32) | t.dwLowDateTime;
        return cast(long)(ticks / 10_000_000) - 11644473600L;
    }
} else {
    import core.stdc.stdio : openFile = fopen, rename;
    import core.stdc.errno : EINTR;
    import core.sys.posix.fcntl : open, O_WRONLY, O_CREAT, O_EXCL, O_CLOEXEC;
    import core.sys.posix.stdlib : realpath;
    import core.sys.posix.sys.stat : stat_t, stat, fstat, fchmod, lstat, S_ISREG, S_ISDIR, S_ISLNK, mkdir;
    import core.sys.posix.unistd : rmdir, unlink, close, posixWrite = write, access, W_OK, geteuid, fchown, getpid;
    version (linux) private extern(C) ptrdiff_t getxattr(const char*, const char*, void*, size_t);
    import core.sys.posix.dirent : opendir, closedir, readdir;
}

// size, mtime, atime и вид записи. Символическая ссылка не наследует тип цели.
private enum Kind : long { other, file, directory, link }
private int metadata(const(char)* p, ref long[4] info)
{
    version (Windows) {
        auto w = wide(p);
        if (!w) return EINVAL;
        WIN32_FILE_ATTRIBUTE_DATA a;
        if (!GetFileAttributesExW(w, GET_FILEEX_INFO_LEVELS.GetFileExInfoStandard, &a)) return winError(GetLastError());
        info[0] = (cast(long)a.nFileSizeHigh << 32) | a.nFileSizeLow;
        info[1] = seconds(a.ftLastWriteTime);
        info[2] = seconds(a.ftLastAccessTime);
        info[3] = (a.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ? Kind.link :
                  (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? Kind.directory : Kind.file;
    } else {
        stat_t a;
        if (lstat(p, &a)) return errno;
        info[0] = a.st_size;
        info[1] = a.st_mtime;
        info[2] = a.st_atime;
        info[3] = S_ISLNK(a.st_mode) ? Kind.link : S_ISDIR(a.st_mode) ? Kind.directory :
                  S_ISREG(a.st_mode) ? Kind.file : Kind.other;
    }
    return 0;
}

extern(C) MsResult!(MsArray*)* ms_fs_stat(const(char)* p)
{
    long[4] info;
    int e = metadata(p, info);
    if (e) {
        char[512] msg;
        return resultErr!(MsArray*)(codeOf(e), describe(msg, "stat", "inspect", p, e));
    }
    auto a = newArray(long.sizeof, 4, false);
    memcpy(a.data, info.ptr, info.sizeof);
    return resultOk(a);
}

// Не полагаемся на stat.size: у /proc и каналов размер заранее неизвестен.
private MsResult!T* readAll(T)(const(char)* p, MsPanicContext* panic)
{
    static if (is(T == char*)) enum op = "readFile";
    else enum op = "readBytes";
    char[512] msg;
    auto f = openFile(p, "rb");
    if (!f) {
        int e = errno;
        version (Windows) {
            long[4] info;
            if (e == EACCES && metadata(p, info) == 0 && info[3] == Kind.directory) e = EISDIR;
        }
        return resultErr!T(e == EISDIR && is(T == char*) ? CODE.IO_ERROR : codeOf(e),
            describe(msg, op, e == EISDIR ? "read" : "open", p, e));
    }
    scope(exit) fclose(f);
    size_t cap = 4096, n = 0;
    auto buf = cast(char*)malloc(cap);
    if (!buf) return resultErr!T(CODE.IO_ERROR, "read: out of memory");
    scope(exit) free(buf);
    while (true) {
        if (n == cap) {
            cap *= 2;
            auto next = cast(char*)realloc(buf, cap);
            if (!next) return resultErr!T(CODE.IO_ERROR, "read: out of memory");
            buf = next;
        }
        auto got = fread(buf + n, 1, cap - n, f);
        n += got;
        if (n > int.max) return resultErr!T(CODE.OUT_OF_RANGE, "read: file exceeds array limit");
        if (!got) break;
    }
    if (ferror(f)) {
        int e = errno;
        return resultErr!T(e == EISDIR && is(T == char*) ? CODE.IO_ERROR : codeOf(e), describe(msg, op, "read", p, e));
    }
    static if (is(T == char*)) {
        if (n && memchr(buf, 0, n)) {
            snprintf(msg.ptr, msg.length, "readFile: '%s' contains a NUL byte, binary files are not supported", p);
            return resultErr!T(CODE.INVALID, msg.ptr);
        }
        auto s = stringFromBytes(buf, n, panic);
        return s ? resultOk(s) : null;
    } else {
        auto a = newArray(1, cast(int)n, false);
        if (n) memcpy(a.data, buf, n);
        return resultOk(a);
    }
}

extern(C) MsResult!(char*)* readFile(const(char)* p, MsPanicContext* panic) { return readAll!(char*)(p, panic); }
extern(C) MsResult!(MsArray*)* ms_fs_read_bytes(const(char)* p) { return readAll!(MsArray*)(p, null); }

// Пишет во временный файл рядом и ставит его на место целиком: сбой или обрыв посреди записи не портит старый файл,
// а читатель не увидит половину. false: так нельзя, писать прямо в файл. Иначе в error 0 или errno.
// shortcut: только POSIX. На Windows замена идёт через ReplaceFileW (права, открытые читатели), её надо проверять там
version (Posix) private bool replaceFile(const(char)* p, const(void)* data, size_t n, ref int error)
{
    stat_t old;
    const bool exists = stat(p, &old) == 0;
    if (exists) {
        // Каталог, устройство, канал, жёсткая ссылка, чужой файл или файл только для чтения: подменять нельзя
        if (!S_ISREG(old.st_mode) || old.st_nlink > 1 || old.st_uid != geteuid() || access(p, W_OK)) return false;
        version (linux) if (getxattr(p, "system.posix_acl_access", null, 0) > 0) return false;
    } else if (errno != ENOENT || lstat(p, &old) == 0) return false; // ссылка в никуда: файл создаст обычная запись

    char* resolved = exists ? realpath(p, null) : null; // подменяем цель ссылки, а не саму ссылку
    if (exists && !resolved) return false;
    scope(exit) free(resolved);
    const(char)* target = exists ? resolved : p;
    size_t folder = strlen(target);
    while (folder && target[folder - 1] != '/') --folder;
    if (!target[folder]) return false; // "" и "каталог/"

    enum SUFFIX = 48;
    auto temporary = cast(char*)malloc(folder + SUFFIX);
    if (!temporary) return false;
    scope(exit) free(temporary);
    memcpy(temporary, target, folder);
    int fd = -1;
    foreach (attempt; 0 .. 100) {
        snprintf(temporary + folder, SUFFIX, ".ms-%d-%u.tmp", cast(int)getpid(), atomicOp!"+="(temporaryNumber, 1));
        fd = open(temporary, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 438); // 0666 с учётом umask
        if (fd >= 0 || errno != EEXIST) break;
    }
    if (fd < 0) return false;

    stat_t fresh;
    if (exists && (fstat(fd, &fresh) || (fresh.st_gid != old.st_gid && fchown(fd, cast(uint)-1, old.st_gid))
                   || fchmod(fd, old.st_mode & 4095))) { // 07777
        close(fd);
        unlink(temporary);
        return false;
    }
    error = 0;
    for (size_t done = 0; done < n && !error;) {
        const written = posixWrite(fd, data + done, n - done);
        if (written > 0) done += written;
        else if (written == 0) error = EIO;
        else if (errno != EINTR) error = errno;
    }
    if (close(fd) && !error && errno != EINTR) error = errno;
    if (!error && !rename(temporary, target)) return true;
    unlink(temporary);
    return error != 0; // подмена не удалась (файл примонтирован отдельно): пишем напрямую
}

private MsResultVoid* put(const(char)* p, const(void)* data, size_t n, const(char)* mode, const(char)* op)
{
    char[512] msg;
    version (Posix) {
        int failed;
        if (!strcmp(mode, "wb") && replaceFile(p, data, n, failed))
            return failed ? resultVoidErr(codeOf(failed), describe(msg, op, "write", p, failed)) : resultVoidOk();
    }
    auto f = openFile(p, mode);
    if (!f) {
        int e = errno;
        return resultVoidErr(codeOf(e), describe(msg, op, "open", p, e));
    }
    int e = 0;
    if (n && fwrite(data, 1, n, f) != n) e = errno ? errno : EIO;
    if (fclose(f) && !e) e = errno ? errno : EIO;
    if (e) return resultVoidErr(codeOf(e), describe(msg, op, "write", p, e));
    return resultVoidOk();
}

extern(C) MsResultVoid* writeFile(const(char)* p, const(char)* s) { return put(p, s, ms_str_len(s), "wb", "writeFile"); }
extern(C) MsResultVoid* appendFile(const(char)* p, const(char)* s) { return put(p, s, ms_str_len(s), "ab", "appendFile"); }
extern(C) MsResultVoid* ms_fs_create(const(char)* p) { return put(p, null, 0, "wbx", "create"); }
extern(C) MsResultVoid* ms_fs_write_bytes(const(char)* p, MsArray* a, bool append)
{
    return put(p, a.data, a.length, append ? "ab" : "wb", append ? "appendBytes" : "writeBytes");
}

extern(C) MsResultVoid* ms_fs_mkdir(const(char)* p)
{
    version (Windows) {
        auto w = wide(p);
        if (!w || !CreateDirectoryW(w, null)) return failure("mkdir", p, w ? winError(GetLastError()) : EINVAL);
    } else if (mkdir(p, 511)) return failure("mkdir", p, errno); // 0777 с учётом umask
    return resultVoidOk();
}

extern(C) MsResultVoid* ms_fs_rmdir(const(char)* p)
{
    version (Windows) {
        auto w = wide(p);
        if (!w || !RemoveDirectoryW(w)) return failure("removeDir", p, w ? winError(GetLastError()) : EINVAL);
    } else if (rmdir(p)) return failure("removeDir", p, errno);
    return resultVoidOk();
}

extern(C) MsResultVoid* ms_fs_remove(const(char)* p)
{
    version (Windows) {
        auto w = wide(p);
        WIN32_FILE_ATTRIBUTE_DATA a;
        if (!w || !GetFileAttributesExW(w, GET_FILEEX_INFO_LEVELS.GetFileExInfoStandard, &a))
            return failure("remove", p, w ? winError(GetLastError()) : EINVAL);
        if (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!(a.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) return failure("remove", p, EISDIR);
            return ms_fs_rmdir(p); // удаляем сам junction
        }
        if (!DeleteFileW(w)) return failure("remove", p, winError(GetLastError()));
    } else if (unlink(p)) return failure("remove", p, errno);
    return resultVoidOk();
}

extern(C) MsResultVoid* ms_fs_rename(const(char)* src, const(char)* dst)
{
    version (Windows) {
        auto a = wide(src), b = wide(dst);
        if (!a || !b || !MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING))
            return failure("rename", src, a && b ? winError(GetLastError()) : EINVAL);
    } else if (rename(src, dst)) return failure("rename", src, errno);
    return resultVoidOk();
}

// Эксклюзивное создание исключает обнуление исходника при копировании на себя.
extern(C) MsResultVoid* ms_fs_copy(const(char)* src, const(char)* dst)
{
    import core.stdc.stdlib : free, malloc;
    enum size = 65536;
    // Не на стеке: кадр больше страницы требует на Windows __chkstk, а его в MinGW нет
    auto buf = cast(ubyte*) malloc(size);
    if (!buf) return failure("copy", src, ENOMEM);
    scope(exit) free(buf);
    auto input = openFile(src, "rb");
    if (!input) return failure("copy", src, errno);
    scope(exit) fclose(input);
    auto output = openFile(dst, "wbx");
    if (!output) return failure("copy", dst, errno);
    int e = 0;
    while (true) {
        auto n = fread(buf, 1, size, input);
        if (ferror(input)) { e = errno ? errno : EIO; break; }
        if (!n) break;
        if (fwrite(buf, 1, n, output) != n) { e = errno ? errno : EIO; break; }
    }
    if (fclose(output) && !e) e = errno ? errno : EIO;
    if (e) {
        ms_fs_remove(dst);
        return failure("copy", src, e);
    }
    return resultVoidOk();
}

private void addName(MsArray* names, const(char)* name)
{
    if (!strcmp(name, ".") || !strcmp(name, "..")) return;
    ms_array_reserve(names, (char*).sizeof, 1);
    (cast(char**)names.data)[names.length++] = stringFromCString(name);
}

extern(C) MsResult!(MsArray*)* ms_fs_names(const(char)* p)
{
    auto names = newArray((char*).sizeof, 0, true);
    int e = 0;
    version (Windows) {
        WIN32_FIND_DATAW entry;
        auto pattern = wide(p, true);
        if (!pattern) return resultErr!(MsArray*)(CODE.INVALID, "readDir: invalid path");
        auto handle = FindFirstFileW(pattern, &entry);
        if (handle == INVALID_HANDLE_VALUE) {
            const err = GetLastError();
            if (err != 2) e = winError(err); // Каталог без совпадений.
        } else {
            scope(exit) FindClose(handle);
            do {
                char[1041] name = void;
                if (!WideCharToMultiByte(65001, 128, entry.cFileName.ptr, -1, name.ptr, name.length, null, null)) {
                    e = EINVAL;
                    break;
                }
                addName(names, name.ptr);
            } while (FindNextFileW(handle, &entry));
            const err = GetLastError();
            if (!e && err != 18) e = winError(err); // ERROR_NO_MORE_FILES
        }
    } else {
        auto dir = opendir(p);
        if (!dir) e = errno;
        else {
            scope(exit) closedir(dir);
            while (true) {
                errno = 0;
                auto entry = readdir(dir);
                if (!entry) { e = errno; break; }
                addName(names, entry.d_name.ptr);
            }
        }
    }
    if (e) {
        char[512] msg;
        return resultErr!(MsArray*)(codeOf(e), describe(msg, "readDir", "list", p, e));
    }
    return resultOk(names);
}

version (Windows) {
    // Не даём заменить открытый каталог ссылкой во время обхода.
    import core.sys.windows.windows : CreateFileW, CloseHandle, FILE_SHARE_READ, FILE_SHARE_WRITE,
        FILE_FLAG_BACKUP_SEMANTICS, FILE_FLAG_OPEN_REPARSE_POINT, OPEN_EXISTING;
    private MsResultVoid* removeTree(const(char)* p, int depth)
    {
        if (depth > 256) return resultVoidErr(CODE.OUT_OF_RANGE, "removeAll: tree too deep");
        long[4] info;
        int e = metadata(p, info);
        if (e) return failure("removeAll", p, e);
        if (info[3] != Kind.directory) return ms_fs_remove(p);
        {
            auto handle = CreateFileW(wide(p), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, null,
                OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, null);
            if (handle == INVALID_HANDLE_VALUE) return failure("removeAll", p, winError(GetLastError()));
            scope(exit) CloseHandle(handle);
            e = metadata(p, info);
            if (e || info[3] != Kind.directory) return failure("removeAll", p, e ? e : ENOTDIR);
            auto list = ms_fs_names(p);
            if (!list.ok) return resultVoidErr(list.code, list.error);
            size_t n = strlen(p);
            foreach (i; 0 .. list.value.length) {
                auto name = (cast(char**)list.value.data)[i];
                auto m = strlen(name);
                auto child = cast(char*)ms_alloc_atomic(n + m + 2);
                memcpy(child, p, n);
                child[n] = '\\';
                memcpy(child + n + 1, name, m + 1);
                auto r = removeTree(child, depth + 1);
                if (!r.ok) return r;
            }
        }
        return ms_fs_rmdir(p);
    }
} else {
    import core.sys.posix.fcntl : AT_FDCWD, AT_REMOVEDIR, O_NOFOLLOW, O_DIRECTORY, O_RDONLY;
    import core.sys.posix.dirent : DIR;
    // Не во всех версиях druntime эти функции POSIX объявлены, поэтому объявляем их сами.
    private extern(C) {
        DIR* fdopendir(int);
        int openat(int, const(char)*, int, ...);
        int unlinkat(int, const(char)*, int);
    }

    // Открываем каждое звено относительно уже проверенного каталога. unlinkat без
    // AT_REMOVEDIR удаляет саму ссылку, а openat с O_NOFOLLOW не откроет её цель.
    private int removeAt(int parent, const(char)* name, int depth)
    {
        if (depth > 256) return EINVAL;
        if (unlinkat(parent, name, 0) == 0) return 0;
        if (errno != EISDIR && errno != EPERM) return errno;
        int fd = openat(parent, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (fd < 0) return errno;
        auto dir = fdopendir(fd);
        if (!dir) { int e = errno; close(fd); return e; }
        scope(exit) closedir(dir);
        while (true) {
            errno = 0;
            auto entry = readdir(dir);
            if (!entry) {
                if (errno) return errno;
                break;
            }
            auto child = entry.d_name.ptr;
            if (!strcmp(child, ".") || !strcmp(child, "..")) continue;
            int e = removeAt(fd, child, depth + 1);
            if (e) return e;
        }
        return unlinkat(parent, name, AT_REMOVEDIR) == 0 ? 0 : errno;
    }

    private int removeTree(const(char)* p)
    {
        import core.stdc.string : strchr;
        int parent = AT_FDCWD;
        scope(exit) if (parent != AT_FDCWD) close(parent);
        if (*p == '/') {
            parent = openat(AT_FDCWD, "/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
            if (parent < 0) return errno;
            p++;
        }
        while (true) {
            auto slash = strchr(p, '/');
            if (!slash) return removeAt(parent, p, 0);
            if (slash != p) {
                auto name = stringFromBytes(p, slash - p);
                int next = openat(parent, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
                if (next < 0) return errno;
                if (parent != AT_FDCWD) close(parent);
                parent = next;
            }
            p = slash + 1;
        }
    }
}

// Не передаём корни, . или .. в обход, даже при прямом вызове из программы.
// У Windows исключаем также псевдонимы вида "dir. ", пути устройств и корни UNC.
private bool validTreeRoot(const(char)* p)
{
    version (Windows) {
        if (p[0] && p[1] == ':') {
            if (p[2] != '/' && p[2] != '\\') return false;
            p += 2;
        }
        if ((p[0] == '/' || p[0] == '\\') && (p[1] == '/' || p[1] == '\\')) return false;
    }
    auto start = p;
    while (true) {
        bool end = !*p || *p == '/';
        version (Windows) {
            if (*p == ':') return false;
            end = end || *p == '\\';
        }
        if (end) {
            auto n = p - start;
            if (n == 2 && start[0] == '.' && start[1] == '.') return false;
            if (!*p && (!n || (n == 1 && *start == '.'))) return false;
            version (Windows) {
                if (n && (p[-1] == ' ' || (p[-1] == '.' && n > 1))) return false;
            }
            if (!*p) return true;
            start = p + 1;
        }
        ++p;
    }
}

extern(C) MsResultVoid* ms_fs_remove_all(const(char)* p)
{
    if (!validTreeRoot(p)) return resultVoidErr(CODE.INVALID, "removeAll: unsafe path");
    version (Windows) return removeTree(p, 0);
    else {
        int e = removeTree(p);
        return e ? failure("removeAll", p, e) : resultVoidOk();
    }
}
