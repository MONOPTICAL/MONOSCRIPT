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

// Files and directories. The code of an error is one of the constants of fs, such as fs.NOT_FOUND
[namespace]fs
|   // The whole file as text. A zero byte is an error. UTF-8 is not checked, see utf8.isValid. For other data use readBytes
|   [result<string>]readFile(string: path)
|   |   return ms_fs_readFile(path)
|
|   // Writes text to a file. Creates the file or replaces its content
|   [result<void>]writeFile(string: path, string: text)
|   |   return ms_fs_writeFile(path, text)
|
|   // Adds text to the end of a file. Creates the file if needed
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
|   // What the system knows about a file, a directory or a link at the time of the call. size is in bytes, times are Unix seconds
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
|   // The whole file as bytes
|   [result<bytes>]readBytes(string: p)
|   |   bytes b = bytes()
|   |   b.data = ms_fs_read_bytes(p)?
|   |   return ok(b)
|
|   // Writes bytes to a file. Creates the file or replaces its content
|   [result<void>]writeBytes(string: p, bytes: b)
|   |   return ms_fs_write_bytes(p, b.data, false)
|
|   // Adds bytes to the end of a file. Creates the file if needed
|   [result<void>]appendBytes(string: p, bytes: b)
|   |   return ms_fs_write_bytes(p, b.data, true)
|
|   // Creates an empty file. An existing file is an error
|   [result<void>]create(string: p)
|   |   return ms_fs_create(p)
|
|   // Copies the content of the file src to a new file dst. An existing dst is an error
|   [result<void>]copy(string: src, string: dst)
|   |   return ms_fs_copy(src, dst)
|
|   // Renames or moves a file or a directory. Can replace an existing file dst
|   [result<void>]rename(string: src, string: dst)
|   |   return ms_fs_rename(src, dst)
|
|   // Removes a file or a link itself. For directories there are removeDir and removeAll
|   [result<void>]remove(string: p)
|   |   return ms_fs_remove(p)
|
|   // Creates one directory. Its parent must exist, see mkdirAll
|   [result<void>]mkdir(string: p)
|   |   return ms_fs_mkdir(p)
|
|   // Removes an empty directory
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
|   // Information about the entry itself: a link is not followed, even a broken one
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
|   // Whether there is such an entry. No access and other failures are errors and not false
|   [result<i1>]exists(string: p)
|   |   result<FileInfo> r = stat(p)
|   |   if r.ok: return ok(true)
|   |   if r.code == fs.NOT_FOUND: return ok(false)
|   |   return err(r.code, r.error)
|
|   // Whether this is an ordinary file. A missing path is an error
|   [result<i1>]isFile(string: p)
|   |   FileInfo f = stat(p)?
|   |   return ok(f.isFile)
|
|   // Whether this is a directory. A missing path is an error
|   [result<i1>]isDir(string: p)
|   |   FileInfo f = stat(p)?
|   |   return ok(f.isDir)
|
|   // Whether this is a symbolic link, on Windows also a junction. A missing path is an error
|   [result<i1>]isSymlink(string: p)
|   |   FileInfo f = stat(p)?
|   |   return ok(f.isSymlink)
|
|   // The size in bytes. A missing path is an error
|   [result<i64>]size(string: p)
|   |   FileInfo f = stat(p)?
|   |   return ok(f.size)
|
|   // Creates a directory with all its parents. An existing directory is not an error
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
|   // The direct entries of a directory, without "." and ".."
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
|   // The paths of everything inside a directory at any depth, each starting with p. Links are listed but not entered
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
|   // Removes a file, a link or a directory with everything inside. Links are not followed.
|   // An empty path and a root are errors. After an error a part may already be removed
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
