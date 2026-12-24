// expect-output: 3 5 4
// Присвоенный final захватывается как раньше. Неприсвоенный не мешает, пока его внутри не читают
[struct]Box
|   i32 v = 0

[i32]main()
|   final i32 x
|   final Box later
|   before ^= [i32]() -> 5
|   task ^= spawn([i32]() -> 4)          // later ещё пуст, копировать нечего
|   x = 3
|   after ^= [i32]() -> x
|   later = Box()
|   echo(cstr(after()) + " " + before() + " " + (wait(task)? else -1))
|   return later.v
