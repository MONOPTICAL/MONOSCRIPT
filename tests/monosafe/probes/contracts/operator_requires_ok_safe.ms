// верно
[struct]V
|   i32 x = 0
|   [i32]operator/(i32: d)
|   |   requires d > 0
|   |   return self.x / d
[i32]main()
|   V a = V()
|   return a / 2
