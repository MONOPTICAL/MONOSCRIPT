// expect-output: 2
i32 b = 1
i32 z = f(3)
i32 a = 1
[i32]f(i32: n)
|   if n > 0: return g(n - 1)
|   return b
[i32]g(i32: n)
|   return f(n)
[i32]main()
|   echo(cstr(z + a))
|   return 0
