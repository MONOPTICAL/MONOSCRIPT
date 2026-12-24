use
|> bytes
|> path

// Вне namespace короткое имя вызывает нативную функцию без рекурсии.
[result<string>]ms_fs_readFile(string: path) @private
|   return readFile(path)

[result<void>]ms_fs_writeFile(string: path, string: text) @private
|   return writeFile(path, text)

[result<void>]ms_fs_appendFile(string: path, string: text) @private
|   return appendFile(path, text)

[namespace]fs
|   [result<string>]readFile(string: path)
|   |   return ms_fs_readFile(path)
|
|   [result<void>]writeFile(string: path, string: text)
|   |   return ms_fs_writeFile(path, text)
|
|   [result<void>]appendFile(string: path, string: text)
|   |   return ms_fs_appendFile(path, text)
|
|   const i32 INVALID = 1
|   const i32 OUT_OF_RANGE = 2
|   const i32 NOT_FOUND = 3
|   const i32 PERMISSION_DENIED = 4
|   const i32 IO_ERROR = 6
|   const i32 ALREADY_EXISTS = 9
|   const i32 NOT_DIRECTORY = 10
|   const i32 IS_DIRECTORY = 11
|   const i32 DIRECTORY_NOT_EMPTY = 12
|   const i32 NO_SPACE = 13
|
|   [struct]FileInfo
|   |   string name = ""
|   |   string path = ""
|   |   i64 size = 0
|   |   i64 modified = 0
|   |   i64 accessed = 0
|   |   i1 isFile = false
|   |   i1 isDir = false
|   |   i1 isSymlink = false
|
|   [result<bytes>]readBytes(string: p)
|   |   bytes b = bytes()
|   |   b.data = ms_fs_read_bytes(p)?
|   |   return ok(b)
|
|   [result<void>]writeBytes(string: p, bytes: b)
|   |   return ms_fs_write_bytes(p, b.data, false)
|
|   [result<void>]appendBytes(string: p, bytes: b)
|   |   return ms_fs_write_bytes(p, b.data, true)
|
|   [result<void>]create(string: p)
|   |   return ms_fs_create(p)
|
|   [result<void>]copy(string: src, string: dst)
|   |   return ms_fs_copy(src, dst)
|
|   [result<void>]rename(string: src, string: dst)
|   |   return ms_fs_rename(src, dst)
|
|   [result<void>]remove(string: p)
|   |   return ms_fs_remove(p)
|
|   [result<void>]mkdir(string: p)
|   |   return ms_fs_mkdir(p)
|
|   [result<void>]removeDir(string: p)
|   |   return ms_fs_rmdir(p)
|
|   // lstat("link/") на POSIX раскрывает ссылку. Не передаём завершающий
|   // разделитель, кроме корня файловой системы или диска.
|   [string]entryPath(string: p) @private @pure
|   |   i32 end = len(p)
|   |   while end > 1 and (p[end - 1] == '/' or (ms_fs_windows() and p[end - 1] == '\\'))
|   |   |   if ms_fs_windows() and end == 3 and p[1] == ':': break
|   |   |   end -= 1
|   |   if end == len(p): return p
|   |   return substr(p, 0, end)
|
|   [result<FileInfo>]stat(string: p)
|   |   if len(p) == 0
|   |   |   return err(fs.INVALID, "stat: empty path")
|   |   array<i64> fields = ms_fs_stat(entryPath(p))?
|   |   if len(fields) < 4: return err(fs.INVALID, "stat: unexpected answer from the system")
|   |   FileInfo info = FileInfo()
|   |   info.name = path.basename(p)
|   |   info.path = p
|   |   info.size = fields[0]
|   |   info.modified = fields[1]
|   |   info.accessed = fields[2]
|   |   info.isFile = fields[3] == 1
|   |   info.isDir = fields[3] == 2
|   |   info.isSymlink = fields[3] == 3
|   |   return ok(info)
|
|   [result<i1>]exists(string: p)
|   |   result<FileInfo> r = stat(p)
|   |   if r.ok: return ok(true)
|   |   if r.code == fs.NOT_FOUND: return ok(false)
|   |   return err(r.code, r.error)
|
|   [result<i1>]isFile(string: p)
|   |   FileInfo f = stat(p)?
|   |   return ok(f.isFile)
|
|   [result<i1>]isDir(string: p)
|   |   FileInfo f = stat(p)?
|   |   return ok(f.isDir)
|
|   [result<i1>]isSymlink(string: p)
|   |   FileInfo f = stat(p)?
|   |   return ok(f.isSymlink)
|
|   [result<i64>]size(string: p)
|   |   FileInfo f = stat(p)?
|   |   return ok(f.size)
|
|   [result<void>]mkdirAll(string: p)
|   |   result<FileInfo> r = stat(p)
|   |   if r.ok
|   |   |   if r.value.isDir: return ok()
|   |   |   return err(fs.NOT_DIRECTORY, "mkdirAll: not a directory: " + p)
|   |   if r.code != fs.NOT_FOUND: return err(r.code, r.error)
|   |   string parent = path.dirname(p)
|   |   if parent == p: return err(r.code, r.error)
|   |   mkdirAll(parent)?
|   |   result<void> made = mkdir(p)
|   |   if made.ok: return ok()
|   |   if made.code == fs.ALREADY_EXISTS
|   |   |   if isDir(p)?: return ok()
|   |   return err(made.code, made.error)
|
|   [result<array<FileInfo>>]readDir(string: p)
|   |   FileInfo dir = stat(p)?
|   |   if !dir.isDir
|   |   |   return err(fs.NOT_DIRECTORY, "readDir: not a directory: " + p)
|   |   array<string> names = ms_fs_names(p)?
|   |   array<FileInfo> entries = []
|   |   reserve(entries, len(names))
|   |   for name in names
|   |   |   FileInfo entry = stat(path.join(p, name))?
|   |   |   push(entries, entry)
|   |   return ok(entries)
|
|   // Имена относительно переданного корня с самим префиксом p. Ссылки не раскрываем.
|   [result<array<string>>]walk(string: p)
|   |   array<string> paths = []
|   |   array<string> pending = [p]
|   |   while len(pending) > 0
|   |   |   string current = pop(pending)
|   |   |   array<FileInfo> entries = readDir(current)?
|   |   |   for entry in entries
|   |   |   |   push(paths, entry.path)
|   |   |   |   if entry.isDir
|   |   |   |   |   push(pending, entry.path)
|   |   return ok(paths)
|
|   [result<void>]removeAll(string: p)
|   |   if len(path.split(p)) == 0
|   |   |   return err(fs.INVALID, "removeAll: empty path or root")
|   |   string target = entryPath(p)
|   |   if ms_fs_windows()
|   |   |   string parent = path.dirname(target)
|   |   |   while parent != path.dirname(parent)
|   |   |   |   if isSymlink(parent)?
|   |   |   |   |   return err(fs.INVALID, "removeAll: link in parent path")
|   |   |   |   parent = path.dirname(parent)
|   |   return ms_fs_remove_all(target)
