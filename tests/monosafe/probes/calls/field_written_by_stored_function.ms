// ошибка
[struct]B
|   i32 n = 1
[void]zero(B: b)
|   b.n = 0
[i32]main()
|   map<string, func<B, void>> t = {}
|   t["z"] = zero
|   B b = B()
|   if b.n == 0: return 0
|   t["z"](b)
|   return 10 / b.n
