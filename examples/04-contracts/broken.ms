// Тут ошибка, и найти её должен компилятор, а не пользователь:
//   ms --verify-strict broken.ms

[i32]percent(i32: part, i32: whole) @pure
|   requires whole > 0
|   return part * 100 / whole

[i32]main()
|   i32 passed = 7
|   i32 total = 0
|   return percent(passed, total)
