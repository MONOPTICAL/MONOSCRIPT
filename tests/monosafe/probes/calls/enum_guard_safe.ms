// верно
[enum]C
|   Red
|   Green = 5
[struct]P
|   C c = C.Red
|   [void]paint()
|   |   if self.c != C.Green: panic("not green")
[P]green()
|   ensures result.c == C.Green
|   P p = P()
|   p.c = C.Green
|   return p
[i32]main()
|   P p = green()
|   p.paint()
|   return 0
