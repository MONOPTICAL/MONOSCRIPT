// ошибка
[i32]f(i32: x)
|   requires x > 0
|   return x
[struct]B
|   func<i32, i32> run = [i32](i32: x) -> f(x)
[i32]main()
|   B b = B()
|   return b.run(0)
