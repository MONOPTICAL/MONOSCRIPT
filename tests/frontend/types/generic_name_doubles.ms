// expect-error: 2: Template Two keeps creating copies of itself with new types
[struct]Two<A, B>
|   i32 v = 0

[i32]deep<T>(T: x, i32: n)
|   if n == 0: return 0
|   Two<T, T> p = Two()
|   return deep(p, n - 1)

[i32]main()
|   echo(cstr(deep(1, 2)))
|   return 0
