// expect-error: 4: Value -5 does not fit in type u32
// Раньше молча получалось 4294967291
[i32]main()
|   u32 e = 5 - 10
|   return 0
