// ошибка
[void]nonempty(string: s)
|   ensures len(s) > 0
|   if len(s) == 0: panic("empty")
[void]drop(array<char>: a)
|   if len(a) > 0: pop(a)
[i32]main()
|   array<char> a = ['x']
|   nonempty(cstr(a))
|   drop(a)
|   return a[0]->i32
