// ошибка
// Своя copy ничего не обещает о длине
[array<i32>]copy(array<i32>: a)
|   array<i32> out = []
|   if len(a) > 5: push(out, a[0])
|   return out

[i32]main()
|   array<i32> a = [1, 2]
|   array<i32> b = copy(a)
|   echo("" + b[1])
|   return 0
