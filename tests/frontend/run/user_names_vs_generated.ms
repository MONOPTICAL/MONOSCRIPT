// expect-output: 222 111
// expect-output: 5 111
// expect-output: 333 111
// expect-output: 111 222
// Имена, которые придумывает компилятор, не совпадают с именами из программы
[struct]Q
|   i32 x = 5

[struct]P
|   i32 x = 0
|   [i32]f()
|   |   return 111

[namespace]P
|   [i32]f()
|   |   return 222

[i32]g()
|   return 222

[i32]__ms_adapter_g()
|   return 111

[i32]__ms_new_Q()
|   return 111

[i32]__lambda1()
|   return 111

[i32]call(func<i32>: f)
|   return f()

[i32]main()
|   echo(call(g) + " " + __ms_adapter_g())
|   q ^= Q()
|   echo(q.x + " " + __ms_new_Q())
|   echo(call([i32]() -> 333) + " " + __lambda1())
|   p ^= P()
|   echo(p.f() + " " + P.f())
|   return 0
