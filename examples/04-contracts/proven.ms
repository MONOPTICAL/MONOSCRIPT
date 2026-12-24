// Тут всё доказано ещё до запуска:
//   ms --verify-strict proven.ms

// Какое бы число ни пришло, ответ от 0 до 7: остаются только три младших бита
[i32]slot(i32: hash) @pure
|   ensures result >= 0 and result < 8
|   return hash band 7

// Индекс любой, а за границу массива не выйдем: slot обещал 0..7, и это доказуемо
[i32]lookup(i32: hash)
|   array<i32> table = [10, 11, 12, 13, 14, 15, 16, 17]
|   i32 i = slot(hash)
|   return table[i]

[i32]main()
|   echo("lookup " + lookup(123456789))
|   echo("lookup " + lookup(-1))
|   return 0
