// expect-output: false
// expect-output: division by zero
// expect-output: false
// expect-output: still alive
// Паника в задаче не роняет программу: wait отдаёт err с сообщением, и его можно ждать повторно
[i32]divide(i32: x)
|   return 10 / x

[i32]main()
|   t ^= spawn([i32]() -> divide(len("")))
|   r ^= wait(t)
|   echo(cstr(r.ok))
|   echo(r.error)
|   again ^= wait(t)
|   echo(cstr(again.ok))
|   echo("still alive")
|   return 0
