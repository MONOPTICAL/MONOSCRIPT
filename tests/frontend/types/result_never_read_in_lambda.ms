// expect-error: Result 'inner' is never checked, its error would be lost
[result<i32>]f()
|   return err("no")
[void]main()
|   func<void> g = [void]():
|   |   result<i32> inner = f()
|   g()
