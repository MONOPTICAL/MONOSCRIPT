// expect-start-error: spawn: the task uses global variable 'total' in bump
i32 total = 0
[i32]bump()
|   total += 1
|   return total
[void]main()
|   func<i32> f = bump
|   task<i32> t = spawn(f)
