// Все функции mono.core.arrays, которые MONOSAFE доказывает целиком. Нет только groupBy
use mono.core.arrays

[i32]main()
|   array<i32> n = [3, 1, 2]
|   arrays.insert(n, 1, 5)
|   arrays.removeAt(n, 0)
|   arrays.swapInArray(n, 0, 1)
|   arrays.reverse(n)
|   arrays.sort(n)
|   arrays.sortBy(n, [i32](i32: x) -> 0 - x)
|   arrays.sortWith(n, [i1](i32: a, i32: b) -> a < b)
|   echo("" + arrays.max(n) + arrays.min(n) + arrays.count(n, 1) + arrays.indexOf(n, 1) + arrays.sum(n))
|   echo("" + arrays.binarySearch(n, 2) + arrays.upperBound(n, 1) + len(arrays.slice(n, 0, 2)) + arrays.contains(n, 3))
|   echo("" + len(arrays.sorted(n)) + len(arrays.reversed(n)) + len(arrays.mapped(n, [i32](i32: x) -> x / 2)))
|   echo("" + len(arrays.filter(n, [i1](i32: x) -> x > 2)) + arrays.fold(n, 0, [i32](i32: a, i32: x) -> x))
|   echo("" + arrays.indexWhere(n, [i1](i32: x) -> x > 2) + arrays.any(n, [i1](i32: x) -> x > 2) + arrays.all(n, [i1](i32: x) -> x > 2))
|   arrays.fill(n, 7)
|   arrays.clear(n)
|   return 0
