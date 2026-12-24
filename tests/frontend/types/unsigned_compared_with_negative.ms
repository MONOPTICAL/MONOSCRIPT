// expect-error: 5: A negative number cannot be compared with u32
// Раньше -1 становилось 4294967295 и a > -1 было всегда ложно
[i32]main()
|   u32 a = 7
|   if a > -1: echo("yes")
|   return 0
