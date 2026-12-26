// ошибка
[result<i32>]half(i32: n)
|   if n % 2 != 0: return err(1, "odd")
|   return ok(n / 2)

result<i32> g = ok(1)
[void]spoil()
|   g = half(3)
[i32]main()
|   if !g.ok: return 0
|   spoil()
|   return g.value
