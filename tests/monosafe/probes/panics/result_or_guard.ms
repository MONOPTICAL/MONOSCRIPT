// ошибка
[result<i32>]half(i32: n)
|   if n % 2 != 0: return err(1, "odd")
|   return ok(n / 2)

[i32]f(i32: n)
|   result<i32> r = half(n)
|   if r.ok or n > 0: return r.value
|   return 0
[i32]main()
|   return f(3)
