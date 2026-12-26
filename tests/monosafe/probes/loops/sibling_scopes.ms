// ошибка
[i32]f(i32: n)
|   array<i32> a = [7]
|   if n > 3
|   |   i32 k = 0
|   |   echo(cstr(a[k]))
|   i32 k = n
|   return a[k]
[i32]main()
|   return f(5)
