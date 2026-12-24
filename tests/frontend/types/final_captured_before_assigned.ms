// expect-error: 6: Final variable 'x' is used before it is assigned
// Лямбда копирует значение при создании, а у x его ещё нет: раньше внутри была пустая ссылка
[i32]main()
|   final string x
|   // чтение внутри лямбды
|   f ^= [i32]() -> len(x)
|   x = "abc"
|   echo(cstr(f()))
|   return 0
