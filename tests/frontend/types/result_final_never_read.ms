// expect-error: Result 'closed' is never checked, its error would be lost
[result<void>]close()
|   return err("no")
[void]main()
|   final result<void> closed
|   closed = close()
