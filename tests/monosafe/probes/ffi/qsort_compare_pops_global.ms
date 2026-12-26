// ошибка
[extern]c("c")
|   [void]qsort(ptr<void>: base, usize: count, usize: size, ptr<void>: compare)
array<i32> numbers = [42, 7, 19, 3]
[i32]ascending(ptr<i32>: a, ptr<i32>: b)
|   if len(numbers) > 1: _ ^= pop(numbers)
|   return 0
[i32]main()
|   unsafe
|   |   c.qsort(data(numbers), len(numbers)->usize, sizeof(i32), callback(ascending))
|   echo("" + numbers[3])
|   return 0
