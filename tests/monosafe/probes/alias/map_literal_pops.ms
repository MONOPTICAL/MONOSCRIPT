// ошибка
[i32]take(array<i32>: a)
|   if len(a) > 0: pop(a)
|   return 0
[i32]main()
|   array<i32> a = [1]
|   map<string, i32> m = {"k": take(a)}
|   return a[0]
