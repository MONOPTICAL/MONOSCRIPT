// ошибка
[result<i32>]half(i32: n)
|   if n % 2 != 0: return err(1, "odd")
|   return ok(n / 2)

[i32]main()
|   result<i32> r = half(4)
|   i32 s = 0
|   if !r.ok: return 0
|   for i in range(4)
|   |   s += r.value
|   |   r = half(i)
|   return s
