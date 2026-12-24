// ошибка
[result<i32>]half(i32: n)
|   if n % 2 != 0: return err(1, "odd")
|   return ok(n / 2)

[i32]main()
|   result<i32> r = half(4)
|   i32 n = 4
|   while r.ok
|   |   n = r.value + 1
|   |   r = half(n)
|   return r.value
