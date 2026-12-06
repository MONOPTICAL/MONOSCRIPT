// Ошибки файлов не роняют программу: код 3 нет файла, 4 нет доступа, 6 каталог вместо файла, 1 нулевой байт
// expect-output: 3 readFile: cannot open '/tmp/ms_test_no_such_dir/x.txt': No such file or directory
// expect-output: 3 writeFile: cannot open '/tmp/ms_test_no_such_dir/x.txt': No such file or directory
// expect-output: 6 readFile: cannot read '/tmp': Is a directory
// expect-output: fallback
[i32]main()
|   result<string> missing = readFile("/tmp/ms_test_no_such_dir/x.txt")
|   echo(cstr(missing.code) + " " + missing.error)
|   result<void> cannot = writeFile("/tmp/ms_test_no_such_dir/x.txt", "x")
|   echo(cstr(cannot.code) + " " + cannot.error)
|   result<string> dir = readFile("/tmp")
|   echo(cstr(dir.code) + " " + dir.error)
|   string text = readFile("/tmp/ms_test_no_such_dir/x.txt")? else "fallback"
|   echo(text)
|   return 0
