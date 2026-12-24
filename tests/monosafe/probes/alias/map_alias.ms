// ошибка
[i32]main()
|   array<i32> a = [1]
|   map<string, array<i32>> m = {"k": a}
|   array<i32> b = m["k"]
|   if len(b) != 1: return 0
|   pop(a)
|   return b[0]
