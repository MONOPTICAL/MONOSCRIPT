// expect-output: ok
// strings на FFI: indexOf, startsWith и toArray зовут @pure extern и сами остаются @pure
use
|> mono.tests
|> mono.core.strings

[extern]libc("c")
|   [usize]strlen(cstr: text)

[i1]pureStart(string: text) @pure
|   return strings.startsWith(text, "ab")

// indexOf и toArray на FFI тоже @pure
[i32]pureFind(string: text) @pure
|   return strings.indexOf(text, "lo") + len(strings.toArray(text))

[i32]main()
|   assert_eq(strings.indexOf("hello", "ll"), 2)
|   assert_eq(strings.indexOf("hello", "xyz"), -1)
|   assert_eq(strings.indexOf("hello", ""), 0)
|   assert_eq(pureStart("abc"), true)
|   assert_eq(pureStart("a"), false)
|   assert_eq(pureFind("hello"), 8)
|   array<char> chars = strings.toArray("привет")
|   assert_eq(len(chars), len("привет"))
|   assert_eq(len(strings.toArray("")), 0)
|   unsafe
|   |   assert_eq(libc.strlen("abc")->i32, 3)
|   echo("ok")
|   return 0
