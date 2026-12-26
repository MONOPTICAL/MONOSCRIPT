// верно
[i32]need(i32: k) @pure
|   ensures result >= 1
|   if k > 3: return 2
|   return 1
[i32]f(i32: a, i32: have)
|   if a == 1 or have < need(a): return 0
|   return 10 / have
[i32]main()
|   return f(2, 5)
