// верно
[result<i32>]half(i32: n)
|   if n % 2 != 0: return err("odd")
|   return ok(n / 2)
[i32]main()
|   match half(8)
|   |   ok(value): return value
|   |   err(_): return 0
