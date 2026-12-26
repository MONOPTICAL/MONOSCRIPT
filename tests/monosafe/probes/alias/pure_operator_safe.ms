// верно
[struct]V
|   i32 x = 0
|   [V]operator+(V: o) @pure
|   |   V r = V()
|   |   r.x = self.x + o.x
|   |   return r
[i32]main()
|   array<i32> a = [0]
|   V v = V() + V()
|   return a[0] + v.x
