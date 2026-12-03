// expect-output: 7
// expect-runtime-error: receive from a closed channel
// После close оставшиеся значения ещё читаются, а пустой закрытый канал это паника
[i32]main()
|   chan<i32> c = chan(2)
|   send(c, 7)
|   close(c)
|   echo(cstr(recv(c)))
|   i32 x = recv(c)
|   return x
