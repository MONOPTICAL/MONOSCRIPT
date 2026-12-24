// верно
[result<i32>]half(i32: n)
|   if n % 2 != 0: return err(1, "odd")
|   return ok(n / 2)

[i32]main()
|   i32 n = half(3)? else 0
|   return n
