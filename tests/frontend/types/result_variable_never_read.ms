// expect-error: Result 'r' is never checked, its error would be lost
[result<void>]save()
|   return err("disk is full")
[void]main()
|   r ^= save()
|   echo("saved!")
