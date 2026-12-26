// ошибка
[i32]f(i32: x)
|   requires x > 0
|   return x
[i32]main()
|   t ^= spawn([i32]() -> f(0))
|   return wait(t)? else 5
