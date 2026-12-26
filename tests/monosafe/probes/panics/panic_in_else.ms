// ошибка
[result<i32>]half(i32: n)
|   if n % 2 != 0: return err(1, "odd")
|   return ok(n / 2)

[void]die(string: s)
|   panic(s)
[i32]main()
|   i32 n = half(3)? else: die("odd"); return 1
|   return n
