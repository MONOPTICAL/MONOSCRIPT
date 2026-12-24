// expect-output: 1 2
array<i32> source = [1]
const array<i32> FIXED = source
[void]main()
|   push(source, 2)
|   echo(cstr(len(FIXED)) + " " + cstr(len(source)))
