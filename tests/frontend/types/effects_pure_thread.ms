// expect-error: @pure function has effect 'thread.spawn'
[i32]worker() @pure
|   return 0

[void]start() @pure
|   t ^= spawn(worker)
