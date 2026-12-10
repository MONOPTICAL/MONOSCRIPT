// expect-output: 3 2
// expect-output: 1 1
// Задача получает копию захваченного массива: её изменения не видны вызывающему, и наоборот
[i32]grow(array<i32>: a)
|   push(a, 99)
|   return len(a)

[i32]growInner(map<string, array<i32>>: m)
|   push(m["k"], 6)
|   return len(m["k"]) - 1

[i32]main()
|   array<i32> a = [1, 2]
|   t ^= spawn([i32]() -> grow(a))
|   echo(cstr(wait(t)? else -1) + " " + cstr(len(a)))
|   map<string, array<i32>> m = {}
|   array<i32> inner = [5]
|   m["k"] = inner
|   u ^= spawn([i32]() -> growInner(m))
|   echo(cstr(wait(u)? else -1) + " " + cstr(len(m["k"])))
|   return 0
