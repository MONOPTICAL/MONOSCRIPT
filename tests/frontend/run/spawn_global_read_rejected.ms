// expect-start-error: spawn: the task uses global variable 'shared'
// Чтение тоже нельзя: main может менять глобальную в это же время
array<i32> shared = [1]

[i32]main()
|   t ^= spawn([i32]() -> len(shared))
|   _ ^= wait(t)
|   return 0
