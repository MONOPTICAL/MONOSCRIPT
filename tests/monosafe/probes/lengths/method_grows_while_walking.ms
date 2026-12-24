// ошибка
[struct]S
|   array<i32> xs = [1]
|   [void]add()
|   |   push(self.xs, 1)
[i32]main()
|   S s = S()
|   for x in s.xs
|   |   s.add()
|   return 0
