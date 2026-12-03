// expect-output: 499500 45
// expect-output: hi
// expect-output: 2.5
// expect-output: z
// expect-output: 42
// expect-output: 7
// expect-output: true
// expect-output: 3
// Задача возвращает значение любого типа: числа, строки, char, структуры, массивы и void
[struct]P
|   i64 x = 0

[P]makeP()
|   P p = P()
|   p.x = 42
|   return p

[array<i32>]three()
|   return [1, 2, 3]

[void]noop()
|   i32 x = 1

[i32]seven()
|   return 7

[i64]work(i64: n)
|   i64 s = 0
|   for i in range(n)
|   |   s = s + i
|   return s

[i32]main()
|   task<i64> a = spawn([i64]() -> work(1000))
|   b ^= spawn([i64]() -> work(10))
|   echo(cstr(wait(a)? else -1) + " " + cstr(wait(b)? else -1))
|   s ^= spawn([string]() -> "hi")
|   echo(wait(s)? else "none")
|   f ^= spawn([f64]() -> 2.5)
|   echo(cstr(wait(f)? else 0.0))
|   c ^= spawn([char]() -> 'z')
|   echo(cstr(wait(c)? else 'a'))
|   p ^= spawn(makeP)
|   rp ^= wait(p)
|   echo(cstr(rp.value.x))
|   n ^= spawn(seven)
|   echo(cstr(wait(n)? else 0))
|   v ^= spawn(noop)
|   rv ^= wait(v)
|   echo(cstr(rv.ok))
|   arr ^= spawn(three)
|   array<i32> fallback = []
|   echo(cstr(len(wait(arr)? else fallback)))
|   return 0
