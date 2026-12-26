// ошибка
[extern]c("c")
|   [i32]close(i32: fd)
|   [ptr<void>]memcpy(ptr<void>: to, ptr<void>: from, usize: n)

[struct]S
|   array<i32> xs = []
|   [void]reset()
|   |   unsafe
|   |   |   c.close(-1)
|   |   pop(self.xs)
[i32]main()
|   array<i32> a = [1]
|   S s = S()
|   s.xs = a
|   s.reset()
|   return a[0]
