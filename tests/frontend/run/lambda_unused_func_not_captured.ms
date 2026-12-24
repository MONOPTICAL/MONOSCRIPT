// expect-output: 1
// expect-output: 5
i32 total = 0
[i32]bump()
|   total += 1
|   return total
[void]main()
|   func<i32> f = bump
|   echo(cstr(f()))
|   task<i32> t = spawn([i32]() -> 5)
|   echo(cstr(wait(t).value))
