// ошибка
[struct]E
|   late i32 v
|   [E]operator+(E: o)
|   |   unset o.v
|   |   return self
[i32]main()
|   E a = E()
|   E b = E()
|   b.v = 1
|   E c = a + b
|   return b.v
