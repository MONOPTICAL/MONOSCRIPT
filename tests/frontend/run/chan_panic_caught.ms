// expect-output: caught: send on a closed channel
// Паника канала ловится attempt, как любая другая
[i32]main()
|   chan<i32> c = chan(1)
|   close(c)
|   attempt
|   |   send(c, 1)
|   panic info
|   |   echo("caught: " + info.message)
|   return 0
