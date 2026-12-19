// expect-output: ok
use
|> mono.tests
|> mono.core.fs
|> mono.core.path
|> mono.core.bytes

[result<void>]exercise(string: root)
|   string nested = path.join([root, "тест", "sub"])
|   fs.mkdirAll(nested)?
|   fs.mkdirAll(nested)?
|   result<void> duplicate = fs.mkdir(nested)
|   assert_eq(duplicate.code, fs.ALREADY_EXISTS)
|   string p = path.join(nested, "данные.bin")
|   assert_eq(fs.exists(p)?, false)
|   fs.create(p)?
|   assert(fs.exists(p)?)
|   assert(fs.isFile(p)?)
|   assert(fs.isDir(nested)?)
|   assert_eq(fs.isSymlink(p)?, false)
|   bytes empty = fs.readBytes(p)?
|   assert_eq(empty.length(), 0)
|   bytes b = bytes(70000)
|   b.set(0, 255->u8)?
|   b.set(69999, 42->u8)?
|   fs.writeBytes(p, b)?
|   fs.appendBytes(p, b)?
|   result<void> collision = fs.create(p)
|   assert_eq(collision.code, fs.ALREADY_EXISTS)
|   result<string> invalid = fs.readFile(p)
|   assert_eq(invalid.code, fs.INVALID)
|   bytes data = fs.readBytes(p)?
|   assert_eq(data.length(), 140000)
|   assert(data.data[0] == 255 and data.data[1] == 0)
|   assert(data.data[70000] == 255 and data.data[139999] == 42)
|   fs.FileInfo f = fs.stat(p)?
|   assert(f.isFile and !f.isDir and !f.isSymlink)
|   assert(f.size == 140000 and f.modified > 0 and f.accessed > 0)
|   assert_eq(f.name, "данные.bin")
|   assert_eq(f.path, p)
|   array<fs.FileInfo> entries = fs.readDir(nested)?
|   assert_eq(len(entries), 1)
|   assert_eq(entries[0].path, p)
|   assert(entries[0].size == 140000)
|   result<array<fs.FileInfo>> bad = fs.readDir(p)
|   assert_eq(bad.code, fs.NOT_DIRECTORY)
|   string dest = path.join(root, "second.bin")
|   fs.copy(p, dest)?
|   result<void> twice = fs.copy(p, dest)
|   assert_eq(twice.code, fs.ALREADY_EXISTS)
|   bytes copied = fs.readBytes(dest)?
|   assert(copied == data)
|   string moved = path.join(root, "third.bin")
|   fs.rename(dest, moved)?
|   assert_eq(fs.exists(dest)?, false)
|   assert(fs.size(moved)? == 140000)
|   array<string> files = fs.walk(root)?
|   assert_eq(len(files), 4)
|   result<void> full = fs.removeDir(nested)
|   assert_eq(full.code, fs.DIRECTORY_NOT_EMPTY)
|   fs.remove(moved)?
|   fs.removeAll(nested)?
|   fs.removeDir(path.dirname(nested))?
|   fs.mkdirAll(nested)?
|   fs.writeFile(p, "привет")?
|   assert_eq(fs.readFile(p)?, "привет")
|   return ok()

[i32]main()
|   string root = "ms_fs_operations_test"
|   fs.mkdir(root)? else: echo(error.error); return 1
|   result<void> checked = exercise(root)
|   fs.removeAll(root)? else: echo(error.error); return 1
|   if !checked.ok
|   |   echo(checked.error)
|   |   return 1
|   assert_eq(fs.exists(root)? else true, false)
|   echo("ok")
|   return 0
