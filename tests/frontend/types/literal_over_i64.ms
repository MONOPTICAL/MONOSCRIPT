// expect-error: 4: The result of this expression does not fit in type i64
// У ^= предел i64, дальше ошибка, а не переполнение
[i32]main()
|   x ^= 9223372036854775807 + 1
|   return 0
