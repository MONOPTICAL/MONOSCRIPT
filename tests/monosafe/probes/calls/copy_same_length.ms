// верно
// copy(a) той же длины, что и a, и дальше живёт отдельно
[i32]last(array<i32>: a)
|   if len(a) == 0: return 0
|   array<i32> b = copy(a)
|   pop(a)
|   return b[len(a)]

[i32]main()
|   array<i32> a = [1, 2]
|   echo("" + last(a))
|   return 0
