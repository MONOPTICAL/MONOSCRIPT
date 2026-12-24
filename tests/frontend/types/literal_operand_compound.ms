// expect-error: 4: Collection literal cannot be an operand of +, store it in a variable first
[i32]main()
|   i32 a = 1
|   a += {"k": 1}
|   return a
