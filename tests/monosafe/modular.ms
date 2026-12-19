[i32]index(i32: x) @pure
|   ensures result >= 0 and result < 4
|   return x band 3

[i32]read(i32: x)
|   array<i32> values = [10, 20, 30, 40]
|   i32 i = index(x)
|   return values[i]

[i32]main()
|   return read(7) - 40
