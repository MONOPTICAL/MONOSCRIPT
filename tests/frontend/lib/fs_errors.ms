// Пути относительные: тест запускается из своей папки, а /tmp есть не везде.
// Ошибки файлов не роняют программу: код 3 нет файла, 4 нет доступа, 6 каталог вместо файла, 1 нулевой байт
// expect-output: 3 readFile: cannot open 'ms_test_no_such_dir/x.txt': No such file or directory
// expect-output: 3 writeFile: cannot open 'ms_test_no_such_dir/x.txt': No such file or directory
// expect-output: 6 readFile: cannot read '.': Is a directory
// expect-output: fallback
[i32]main()
|   result<string> missing = readFile("ms_test_no_such_dir/x.txt")
|   echo(cstr(missing.code) + " " + missing.error)
|   result<void> cannot = writeFile("ms_test_no_such_dir/x.txt", "x")
|   echo(cstr(cannot.code) + " " + cannot.error)
|   result<string> dir = readFile(".")
|   echo(cstr(dir.code) + " " + dir.error)
|   string text = readFile("ms_test_no_such_dir/x.txt")? else "fallback"
|   echo(text)
|   return 0
