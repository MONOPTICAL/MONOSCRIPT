// ошибка
[enum]C
|   Red
|   Green
[struct]P
|   C c = C.Green
|   [void]paint()
|   |   if self.c != C.Green: panic("not green")
|   |   self.c = C.Red
[i32]main()
|   P p = P()
|   if p.c != C.Green: return 0
|   p.paint()
|   p.paint()
|   return 0
