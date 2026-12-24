// expect-error: 4: Value 256 does not fit in type u8
// Каждый литерал в u8 влезает, а сумма нет: раньше молча получался 0
[i32]main()
|   u8 g = 255 + 1
|   return 0
