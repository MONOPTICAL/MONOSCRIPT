// ошибка
[struct]V
|   i32 at = 0
|   [V]operator+(V: o)
|   |   self.at = 9
|   |   return o
[i32]main()
|   array<i32> a = [1]
|   V v = V()
|   if v.at != 0: return 0
|   V c = v + v
|   return a[v.at]
