// ошибка
array<i32> g = [1, 2]
[void]drop(array<i32>: x)
|   pop(x)
[i32]main()
|   drop(g)
|   return g[1]
