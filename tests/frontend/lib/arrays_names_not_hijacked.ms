// expect-output: 123
// expect-output: 3 2 1
// Свои sort и swapInArray у пользователя не подменяют те, что arrays зовёт внутри себя
use
|> mono.core.arrays

[void]swapInArray(array<i32>: a, i32: i, i32: j)
|   echo("user swap")

[void]sort(array<i32>: a)
|   echo("user sort")

[i32]main()
|   array<i32> a = [3, 1, 2]
|   b ^= arrays.sorted(a)
|   echo(cstr(b[0]) + cstr(b[1]) + cstr(b[2]))
|   array<i32> c = [1, 2, 3]
|   arrays.reverse(c)
|   echo(cstr(c[0]) + " " + cstr(c[1]) + " " + cstr(c[2]))
|   return 0
