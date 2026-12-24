// верно
[result<i32>]half(i32: n)
|   if n % 2 != 0: return err(1, "odd")
|   return ok(n / 2)

[i32]main()
|   result<i32> r = half(0)
|   if !r.ok: return 1
|   result<i32> q = r
|   return q.value
