// expect-output: 2.5
// expect-output: z
// expect-output: true
// expect-output: 42
// expect-output: 3
// expect-output: -5
// В канале едут значения любого типа: числа, char, i1, структуры и массивы
[struct]P
|   i64 x = 0

[i32]main()
|   chan<f64> reals = chan(1)
|   send(reals, 2.5)
|   echo(cstr(recv(reals)))
|   chan<char> chars = chan(1)
|   send(chars, 'z')
|   echo(cstr(recv(chars)))
|   chan<i1> flags = chan(1)
|   send(flags, true)
|   echo(cstr(recv(flags)))
|   chan<P> points = chan(1)
|   P p = P()
|   p.x = 42
|   send(points, p)
|   echo(cstr(recv(points).x))
|   chan<array<i32>> arrays = chan(1)
|   array<i32> a = [1, 2, 3]
|   send(arrays, a)
|   echo(cstr(len(recv(arrays))))
|   chan<i32> small = chan(1)
|   send(small, -5)
|   echo(cstr(recv(small)))
|   return 0
