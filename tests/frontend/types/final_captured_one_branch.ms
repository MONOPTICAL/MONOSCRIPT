// expect-error: 7: Final variable 'x' is used before it is assigned
[i32]main()
|   final i32 x
|   i32 k = 1
|   if k == 1
|   |   x = 3
|   f ^= [i32]() -> x
|   echo(cstr(f()))
|   return 0
