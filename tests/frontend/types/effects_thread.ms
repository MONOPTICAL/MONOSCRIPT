// expect-error: undeclared effect 'io.stdout'
[i32]taskBody()
|   echo("thread")
|   return 0

[i32]main() @effects(thread.spawn, sync)
|   t ^= spawn(taskBody)
|   return wait(t)? else -1
