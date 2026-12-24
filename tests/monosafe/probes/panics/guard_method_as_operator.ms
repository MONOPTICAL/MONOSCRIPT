// ошибка
[struct]V
|   i32 n = 0
|   [V]operator/(V: o)
|   |   if o.n == 0: panic("zero")
|   |   return self
[i32]main()
|   V a = V()
|   V b = a / a
|   return 0
