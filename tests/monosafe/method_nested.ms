// Метод через поле проверяется так же, как обычный: раньше такой вызов молча пропускали
[struct]Box
|   array<i32> items = [1, 2]
|   [i32]take(i32: n)
|   |   requires n > 0
|   |   return n

[struct]Holder
|   Box box = Box()
|   [Box]same()
|   |   return self.box

[struct]Outer
|   Holder holder = Holder()

[i32]main()
|   Outer o = Outer()
|   o.holder.box.take(1)
|   o.holder.same().take(2)
|   return 0
