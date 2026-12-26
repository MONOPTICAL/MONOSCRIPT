// expect: ok
// Лямбда зовёт захваченный параметр: эффекты те же, что у аргумента, а не unknown
[void]call(func<void>: action) @effects(action)
|   action()

[void]later(func<void>: action) @effects(action, thread.spawn, sync)
|   t ^= spawn([void]() -> call(action))
|   _ ^= wait(t)

[void]nested(func<void>: action) @effects(action)
|   outer ^= [void]():
|   |   inner ^= [void]() -> action()
|   |   inner()
|   outer()

[void]known() @effects(io.stdout)
|   say ^= [void]() -> echo("x")
|   call([void]() -> say())

[void]quiet() @pure
|   return

[void]silent() @effects(thread.spawn, sync)
|   nested(quiet)
|   later(quiet)

[i32]main() @effects(io.stdout, thread.spawn, sync)
|   silent()
|   nested(known)
|   later(known)
|   return 0
