// expect-output: true
// expect-output: 0
// expect-output: 0
// expect-output: []
// У успешной задачи error это "", как у ok(), а не пустая ссылка
[void]nothing()
|   return

[i32]main()
|   t ^= spawn([i32]() -> 5)
|   r ^= wait(t)
|   echo(cstr(r.ok))
|   echo(cstr(len(r.error)))
|   echo(cstr(r.code))
|   v ^= wait(spawn(nothing))
|   echo("[" + v.error + "]")
|   return 0
