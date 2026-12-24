// expect-error: 4: The next value after 2147483647 does not fit i32: give B its own value
[enum]E
|   A = 2147483647
|   B

[i32]main()
|   return 0
