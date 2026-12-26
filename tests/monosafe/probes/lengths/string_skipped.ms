// ошибка
[string]f(string: s)
|   ensures len(result) == len(s)
|   string out = ""
|   for c in s
|   |   if c != 'b': out += c
|   return out
[i32]main()
|   return len(f("abc"))
