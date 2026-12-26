// expect-error: 9: Collection literal cannot be an operand of +, store it in a variable first
[struct]V
|   i32 n = 0
|   [V]operator+(array<i32>: a)
|   |   return V()

[i32]main()
|   V v = V()
|   w ^= [1] + v
|   return 0
