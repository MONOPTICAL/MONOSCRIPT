// expect-error: 5: Template deep keeps creating copies of itself with new types
// Раньше компилятор не останавливался, пока не кончалась память
[i32]deep<T>(T: x, i32: n)
|   if n == 0: return 0
|   return deep([x], n - 1)

[i32]main()
|   echo(cstr(deep(1, 2)))
|   return 0
