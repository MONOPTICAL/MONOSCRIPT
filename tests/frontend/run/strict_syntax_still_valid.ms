// expect-output: 3 a */ b
// expect-output: 3
// expect-output: 9 6
// expect-output: 5
// expect-output: -2147483648 -2147483647 2147483647 7
/* a */ [i32]inc(i32: x)
|   return x + 1

[i32]apply(func<i32,i32>: f, i32: x)
|   return f(x)

[struct]R
|   [i32]requires(i32: x)   // У метода это обычное имя: перед ним всегда точка
|   |   return x

[enum]E
|   A = -2147483648
|   B
|   C = 2147483647
|   D = 007

/* two *
 / lines */
[i32]main()
|   i32 a = 6 /*x*/ / /**/ 2 /* y * z / */
|   echo(cstr(a) + " a */ b") // */ here
|	i32	b	=	1	// между словами табы
|   |   |> inc()
|   |> inc()
|   echo(cstr(b))
|   func<i32,i32> twice = [i32](i32: x):
|   |   return x * 2
|   i32 c = twice(4)
|   |> inc()
|   i32 d = apply([i32](i32: x):
|   |   i32 y = x
|   |   |> inc()
|   |   return y
|   , 4)
|   |> inc()
|   echo(cstr(c) + " " + d)
|   R r = R()
|   echo(cstr(r.requires(5)))
|   echo(cstr(E.A->i32) + " " + (E.B->i32) + " " + (E.C->i32) + " " + (E.D->i32))
|   return 0
