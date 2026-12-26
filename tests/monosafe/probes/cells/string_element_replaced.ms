// ошибка
[i32]main()
|   array<string> a = ["ab", "c"]
|   if len(a[0]) < 2: return 0
|   a[0] = ""
|   return a[0][1]->i32
