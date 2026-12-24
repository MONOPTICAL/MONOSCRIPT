// expect-error: 10: Type mismatch: expected i32, got main.P#2
// Вторая P из соседнего блока это отдельный тип, в сообщении её видно по номеру
[i32]main()
|   if 1 == 1
|   |   [struct]P
|   |   |   i32 x = 1
|   if 1 == 1
|   |   [struct]P
|   |   |   i32 x = 2
|   |   i32 n = P()
|   return 0
