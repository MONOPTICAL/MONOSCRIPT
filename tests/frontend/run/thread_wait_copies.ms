// expect-output: 1 1 2
// Каждый wait отдаёт свою копию
[void]main()
|   task<array<i32>> t = spawn([array<i32>]() -> [1])
|   array<i32> a = wait(t).value
|   array<i32> b = wait(t).value
|   push(a, 2)
|   echo(cstr(len(b)) + " " + cstr(len(wait(t).value)) + " " + cstr(len(a)))
