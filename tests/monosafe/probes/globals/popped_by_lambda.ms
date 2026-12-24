// ошибка
array<i32> g = [1, 2]
[void]drop()
|   pop(g)
[void]call(func: h() -> void)
|   h()
[i32]main()
|   call([void]() -> drop())
|   return g[1]
