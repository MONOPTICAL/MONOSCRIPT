// Сколько раз цикл по range добавил в массив, столько в нём и элементов
[array<i32>]squares(i32: n)
|   requires n >= 0
|   ensures len(result) == n
|   array<i32> out = []
|   for i in range(n)
|   |   push(out, i * i)
|   return out

[array<i32>]between(i32: from, i32: to)
|   requires from >= 0 and to >= from
|   ensures len(result) == to - from
|   array<i32> out = []
|   for i in range(from, to)
|   |   if i % 2 == 0: push(out, i)
|   |   else: push(out, -i)
|   return out

[array<i32>]even(i32: n)
|   requires n >= 0
|   ensures len(result) <= n
|   array<i32> out = []
|   for i in range(n)
|   |   if i % 2 == 1: continue
|   |   push(out, i)
|   return out

[i32]main()
|   return len(squares(3)) + len(between(2, 5)) + len(even(4)) - 8
