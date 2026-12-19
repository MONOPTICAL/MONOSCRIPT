// expect-output: ok
use
|> mono.core.path
|> mono.tests

[string]clean(string: p) @pure
|   return path.normalize(p)

[i32]main()
|   string sep = path.SEPARATOR
|   assert_eq(path.join("home", "file"), "home" + sep + "file")
|   assert_eq(path.join(["abc", "", "src", "main.ms"]), "abc" + sep + "src" + sep + "main.ms")
|   assert_eq(path.basename("a/b/file.tar.gz"), "file.tar.gz")
|   assert_eq(path.dirname("a/b/"), "a")
|   assert_eq(path.dirname("file"), ".")
|   assert_eq(path.parent("/a"), "/")
|   assert_eq(path.basename("/"), "")
|   assert_eq(path.dirname(sep), sep)
|   assert_eq(path.dirname(""), ".")
|   assert_eq(path.extension("a.b/.profile"), "")
|   assert_eq(path.extension("a/.env.local"), ".local")
|   assert_eq(path.stem("a/b/file.tar.gz"), "file.tar")
|   assert_eq(path.changeExtension("test.ms", "ll"), "test.ll")
|   assert_eq(path.changeExtension(".env", ".bak"), ".env.bak")
|   assert_eq(path.changeExtension("test.ms", ""), "test")
|   assert_eq(clean("a//./b/../c"), "a" + sep + "c")
|   assert_eq(clean(""), ".")
|   assert_eq(clean("a/.."), ".")
|   assert_eq(clean("../a/../../b"), ".." + sep + ".." + sep + "b")
|   assert_eq(clean("/../../a"), sep + "a")
|   assert_eq(path.relative("x/a", "x/b"), ".." + sep + "b")
|   assert_eq(path.relative("a", "a"), ".")
|   assert_eq(path.relative("a", "."), "..")
|   assert_eq(path.relative(".", "file"), "file")
|   assert(path.isRelative("src/main.ms"))
|   array<string> parts = path.split("/путь//к/файлу/")
|   assert_eq(len(parts), 3)
|   assert_eq(parts[2], "файлу")
|   if sep == "/"
|   |   assert_eq(path.PATH_SEPARATOR, ":")
|   |   assert(path.isAbsolute("/home"))
|   |   assert_eq(path.join("a", "/b"), "/b")
|   |   assert_eq(path.basename("a\\b"), "a\\b")
|   else
|   |   assert_eq(path.PATH_SEPARATOR, ";")
|   |   assert(path.isAbsolute("C:\\home"))
|   |   assert(path.isRelative("C:home"))
|   |   assert_eq(clean("C:/home/../dir"), "C:\\dir")
|   |   assert_eq(path.dirname("C:\\file"), "C:\\")
|   |   assert_eq(path.dirname("C:\\"), "C:\\")
|   |   assert_eq(path.join("C:\\a", "\\b"), "C:\\b")
|   |   assert_eq(path.relative("C:/a", "D:/b"), "D:\\b")
|   |   assert_eq(clean("\\\\host\\share\\..\\a"), "\\\\host\\share\\a")
|   echo("ok")
|   return 0
