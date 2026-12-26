// expect-start-error: send: the func value uses global variable 'total' in bump
i32 total = 0
[i32]bump()
|   total += 1
|   return total
[void]main()
|   chan<func<i32>> c = chan(1)
|   send(c, bump)
