// expect-error: 4: Collection literal cannot be an operand of <, store it in a variable first
[i32]main()
|   array<i32> a = [10, 20]
|   if a[0] < [1] and a[1] == 20
|   |   return 1
|   return 0
