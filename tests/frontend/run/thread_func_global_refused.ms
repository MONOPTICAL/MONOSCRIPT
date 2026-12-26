// expect-output: bump uses global variable 'total', it cannot be passed to another thread
// expect-output: 4
// expect-output: bump uses global variable 'total', it cannot be passed to another thread
// expect-output: a func value uses global variable 'total', it cannot be passed to another thread
// expect-output: 0
i32 total = 0
[i32]bump()
|   total += 1
|   return total
[i32]go(func<i32>: f)
|   task<i32> t = spawn([i32]() -> f())
|   return wait(t).value
[struct]H
|   func<i32> f = [i32]() -> 0
[void]main()
|   attempt
|   |   echo(cstr(go(bump)))
|   panic e
|   |   echo(e.message)
|   echo(cstr(go([i32]() -> 4)))
|   array<func<i32>> fs = [bump]
|   attempt
|   |   task<i32> t = spawn([i32]() -> fs[0]())
|   panic e
|   |   echo(e.message)
|   H h = H()
|   h.f = [i32]() -> total + 1
|   chan<H> c = chan(1)
|   attempt
|   |   send(c, h)
|   panic e
|   |   echo(e.message)
|   echo(cstr(total))
