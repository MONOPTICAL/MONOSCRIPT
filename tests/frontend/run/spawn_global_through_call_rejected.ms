// expect-start-error: spawn: the task uses global variable 'counter' in bump
// Глобальную находят и через цепочку вызовов helper -> bump
i32 counter = 0

[void]bump()
|   counter = counter + 1

[i32]helper()
|   bump()
|   return 0

[i32]main()
|   t ^= spawn(helper)
|   _ ^= wait(t)
|   return 0
