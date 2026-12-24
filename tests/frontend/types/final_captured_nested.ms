// expect-error: 6: Final variable 'x' is used before it is assigned
[i32]main()
|   final i32 x
|   f ^= [i32]():
|   |   // лямбда в лямбде тоже не видит значения
|   |   g ^= [i32]() -> x
|   |   return g()
|   x = 3
|   echo(cstr(f()))
|   return 0
