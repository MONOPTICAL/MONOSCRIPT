// ошибка
[result<i32>]half(i32: n)
|   if n % 2 != 0: return err(1, "odd")
|   return ok(n / 2)

[struct]P
|   result<i32> r = ok(1)
[i32]f(P: p, P: q)
|   if !p.r.ok: return 0
|   q.r = half(3)
|   return p.r.value
[i32]main()
|   P p = P()
|   return f(p, p)
