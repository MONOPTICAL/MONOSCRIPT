// readFile/writeFile/appendFile возвращают result: запись, дописывание, чтение, пустой файл, UTF-8
// expect-output: hello
// expect-output: world
// expect-output: 12 true
// expect-output: 0
// expect-output: привет 12

[result<void>]run()
|   string path = "/tmp/ms_test_fs_read_write.txt"
|   writeFile(path, "hello\n")?
|   appendFile(path, "world\n")?
|   string text = readFile(path)?
|   for line in split(strim(text), "\n")
|   |   echo(line)
|   echo(cstr(len(text)) + " " + cstr(endsWith(text, "\n")))
|   writeFile(path, "")?
|   echo(cstr(len(readFile(path)?)))
|   writeFile(path, "привет")?
|   string ru = readFile(path)?
|   echo(ru + " " + cstr(len(ru)))
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   return 0
