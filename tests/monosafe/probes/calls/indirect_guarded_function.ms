// ошибка
[i32]positive(i32: n)
|   if n < 0: panic("negative")
|   return n
[i32]main()
|   map<string, func<i32, i32>> t = {"p": positive}
|   return t["p"](-1)
