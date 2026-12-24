// ошибка
[i32]main()
|   array<i32> a = [1]
|   map<string, array<i32>> m = {}
|   m["k"] = a
|   pop(m["k"])
|   return a[0]
