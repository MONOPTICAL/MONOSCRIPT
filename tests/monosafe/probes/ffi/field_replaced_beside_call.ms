// ошибка
[extern]c("c")
|   [i32]close(i32: fd)
|   [ptr<void>]memcpy(ptr<void>: to, ptr<void>: from, usize: n)

[struct]S
|   array<i32> xs = [1]
|   [void]reset()
|   |   unsafe
|   |   |   c.close(-1)
|   |   self.xs = []
[i32]main()
|   S s = S()
|   s.reset()
|   return s.xs[0]
