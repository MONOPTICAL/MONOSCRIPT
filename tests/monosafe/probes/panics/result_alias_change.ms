// ошибка
[result<i32>]half(i32: n)
|   if n % 2 != 0: return err(1, "odd")
|   return ok(n / 2)

[i32]main()
|   result<i32> r = half(2)
|   result<i32> q = r
|   r = half(3)
|   if q.ok: return r.value
|   return 0
