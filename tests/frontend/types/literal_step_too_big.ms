// expect-error: 4: Value 200 does not fit in type i8
// 100 * 2 / 2 это 100, но в i8 промежуточное 200 завернулось бы, и получилось бы -28
[i32]main()
|   i8 x = 100 * 2 / 2
|   return 0
