// quicksort: случайные, одинаковые, уже упорядоченные и обратные массивы длиннее порога вставок
// expect-output: true true true true
// expect-output: apple apple rasp
use
|> mono.core.arrays

[i1]ascending(array<i32>: a)
|   for i in range(1, len(a))
|   |   if a[i - 1] > a[i]: return false
|   return true

[i32]main()
|   array<i32> random = []
|   array<i32> same = []
|   array<i32> up = []
|   array<i32> down = []
|   i64 seed = 12345
|   for i in range(5000)
|   |   seed = (seed * 1103515245 + 12345) % 2147483648
|   |   push(random, (seed % 1000)->i32)
|   |   push(same, 4)
|   |   push(up, i)
|   |   push(down, 5000 - i)
|   arrays.sort(random)
|   arrays.sort(same)
|   arrays.sort(up)
|   arrays.sort(down)
|   echo(cstr(ascending(random)) + " " + cstr(ascending(same)) + " " + cstr(ascending(up)) + " " + cstr(ascending(down)))
|   array<string> w = ["pear", "apple", "fig", "kiwi", "banana", "cherry", "date", "grape", "lime", "lemon", "mango", "melon", "nut", "olive", "peach", "plum", "quince", "rasp", "apple"]
|   arrays.sort(w)
|   echo(w[0] + " " + w[1] + " " + w[18])
|   return 0
