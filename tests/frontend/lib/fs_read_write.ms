// readFile/writeFile/appendFile возвращают result: запись, дописывание, чтение, пустой файл, UTF-8
// expect-output: hello
// expect-output: world
// expect-output: 12 true
// expect-output: 0
// expect-output: привет 12

use
|> mono.core.fs
|> mono.core.strings

[result<void>]run()
|   string path = "ms_test_fs_read_write.txt"
|   fs.writeFile(path, "hello\n")?
|   fs.appendFile(path, "world\n")?
|   string text = fs.readFile(path)?
|   for line in strings.split(strings.trim(text), "\n")
|   |   echo(line)
|   echo(cstr(len(text)) + " " + cstr(strings.endsWith(text, "\n")))
|   fs.writeFile(path, "")?
|   echo(cstr(len(fs.readFile(path)?)))
|   fs.writeFile(path, "привет")?
|   string ru = fs.readFile(path)?
|   echo(ru + " " + cstr(len(ru)))
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   return 0
