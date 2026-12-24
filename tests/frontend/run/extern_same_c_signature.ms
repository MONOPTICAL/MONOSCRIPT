// expect-output: 5 5 7
// Знак числа и тип под указателем для C не важны: это одно и то же объявление
[extern]a("c")
|   [u64]strlen(cstr: s)
|   [i32]abs(i32: v)
[extern]b("c")
|   [i64]strlen(ptr<char>: s)
|   [u32]abs(i32: v)
[void]main()
|   string s = "hello"
|   unsafe
|   |   echo(cstr(a.strlen(s)) + " " + b.strlen(data(s)) + " " + b.abs(-7))
