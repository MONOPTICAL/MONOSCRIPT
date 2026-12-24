[namespace]arrays
|   // Функции для swap в массивах
|   [void]swapInArray<T, Q>(array<Q>: arr, T: i, T: j)
|   |   // Потому что у нас тут д0хуя питон, то литералы передаются по значению, а не по ссылке
|   |   // Поэтому н1хуя через swap обычные переменные не сработают
|   |   // Нужно менять элементы массива напрямую который кстати вот приколь передаётся по ссылке
|   |   Q tmp = arr[i]
|   |   arr[i] = arr[j]
|   |   arr[j] = tmp
|   
|   // Вставками: на коротких кусках быстрее quicksort
|   [void]insertionSort<T>(array<T>: arr, i32: lo, i32: hi) @private
|   |   for i in range(lo + 1, hi + 1)
|   |   |   T value = arr[i]
|   |   |   i32 j = i - 1
|   |   |   while j >= lo and arr[j] > value
|   |   |   |   arr[j + 1] = arr[j]
|   |   |   |   j = j - 1
|   |   |   arr[j + 1] = value
|   
|   // Quicksort на [lo, hi]: опорный элемент из середины, рекурсия в меньшую часть, большая
|   // крутится в цикле, поэтому глубина стека не больше log2(n)
|   [void]quickSort<T>(array<T>: arr, i32: lo, i32: hi) @private
|   |   while hi - lo > 16
|   |   |   T pivot = arr[lo + (hi - lo) / 2]
|   |   |   i32 i = lo
|   |   |   i32 j = hi
|   |   |   while i <= j
|   |   |   |   while arr[i] < pivot
|   |   |   |   |   i = i + 1
|   |   |   |   while arr[j] > pivot
|   |   |   |   |   j = j - 1
|   |   |   |   if i <= j
|   |   |   |   |   swapInArray(arr, i, j)
|   |   |   |   |   i = i + 1
|   |   |   |   |   j = j - 1
|   |   |   if j - lo < hi - i
|   |   |   |   quickSort(arr, lo, j)
|   |   |   |   lo = i
|   |   |   else
|   |   |   |   quickSort(arr, i, hi)
|   |   |   |   hi = j
|   |   insertionSort(arr, lo, hi)
|   
|   // Сортировка на месте по возрастанию, quicksort: в среднем O(n log n), не стабильная
|   [void]sort<T>(array<T>: arr)
|   |   if len(arr) <= 1
|   |   |   return null
|   |   quickSort(arr, 0, len(arr) - 1)
|   
|   // Функция возвращает новый отсортированный массив, не изменяя оригинальный
|   [array<T>]sorted<T>(array<T>: arr)
|   |   array<T> result = copy(arr)
|   |   sort(result)
|   |   return result
|   
|   // Функция проверки наличия элемента в массиве, возвращает количество вхождений
|   [i32]count<T>(array<T>: arr, T: value) @pure
|   |   i32 result = 0
|   |   
|   |   if len(arr) == 0
|   |   |   return 0
|   |   
|   |   for i in arr
|   |   |   if i == value
|   |   |   |   result = result + 1
|   |   |   
|   |   
|   |   return result
|   
|   // Функция поиска индекса элемента в массиве, возвращает -1 если не найден
|   [i32]indexOf<T>(array<T>: arr, T: value) @pure
|   |   
|   |   for i in range(len(arr))
|   |   |   if arr[i] == value
|   |   |   |   return i
|   |   |   
|   |   
|   |   return -1
|   
|   // Функция отображения элементов массива через заданную функцию, возвращает новый массив
|   [array<Q>]mapped<T, Q>(array<T>: arr, func: f(T: x) -> Q)
|   |   array<Q> result = []
|   |   for i in arr
|   |   |   push(result, f(i))
|   |   
|   |   return result
|   
|   // Функция фильтрации: оставляет элементы, для которых f вернула true
|   [array<T>]filter<T>(array<T>: arr, func: f(T: x) -> i1)
|   |   array<T> result = []
|   |   for i in arr
|   |   |   if f(i)
|   |   |   |   push(result, i)
|   |   
|   |   return result
|   
|   // Функция реверса массива, изменяет элементы оригинального массива
|   [void]reverse<T>(array<T>: arr)
|   |   i32 n = len(arr)
|   |   for i in range(n / 2)
|   |   |   swapInArray(arr, i, n - i - 1)
|   
|   // Функция получения реверсированного массива, не изменяет оригинальный массив
|   [array<T>]reversed<T>(array<T>: arr)
|   |   array<T> result = []
|   |   for i in range(len(arr))
|   |   |   push(result, arr[len(arr) - 1 - i])
|   |   
|   |   return result
|   
|   // Возвращает копию элементов [start, end); неверные границы дают пустой массив
|   [array<T>]slice<T>(array<T>: arr, i32: start, i32: end)
|   |   array<T> result = []
|   |   if start >= end or start < 0 or end > len(arr)
|   |   |   return result
|   |   for i in range(start, end)
|   |   |   push(result, arr[i])
|   |   
|   |   return result
|   
   // Проверка наличия элемента в массиве, возвращает true если элемент найден, иначе false
|   [i1]contains<T>(array<T>: arr, T: element) @pure
|   |   for i in arr
|   |   |   if i == element
|   |   |   |   return true
|   |   
|   |   return false
|   
|   // Максимальный элемент; на пустом массиве паника выхода за границы
|   [T]max<T>(array<T>: arr) @pure
|   |   T result = arr[0]
|   |   for i in arr
|   |   |   if i > result
|   |   |   |   result = i
|   |   |   
|   |   
|   |   return result
|   
|   // Минимальный элемент; на пустом массиве паника выхода за границы
|   [T]min<T>(array<T>: arr) @pure
|   |   T result = arr[0]
|   |   for i in arr
|   |   |   if i < result
|   |   |   |   result = i
|   |   |   
|   |   
|   |   return result
|   
|   // Удаление элемента по индексу; неверный индекс даёт панику выхода за границы
|   [void]removeAt<T>(array<T>: arr, i32: index)
|   |   arr[index] = arr[index] // проверка границ до изменения массива
|   |   for i in range(index, len(arr) - 1)
|   |   |   arr[i] = arr[i + 1]
|   |   
|   |   pop(arr)
|   
|   // Вставка элемента по индексу (index == len добавляет в конец); иначе паника выхода за границы
|   [void]insert<T>(array<T>: arr, i32: index, T: element)
|   |   if index != len(arr)
|   |   |   arr[index] = arr[index] // проверка границ до push, чтобы не испортить массив
|   |   push(arr, element)
|   |   for k in range(len(arr) - 1 - index)
|   |   |   i32 i = len(arr) - 1 - k
|   |   |   arr[i] = arr[i - 1]
|   |   
|   |   arr[index] = element
|   
|   // Сумма элементов, пустой массив даёт 0
|   [i64]sum<T>(array<T>: arr) @pure
|   |   i64 result = 0
|   |   for i in arr
|   |   |   result = result + i
|   |   
|   |   return result
|   
   // Очистка массива, удаляет все элементы
|   [void]clear<T>(array<T>: arr)
|   |   while len(arr) > 0
|   |   |   pop(arr)
|
|   // Для ссылочных типов все элементы будут ссылаться на один объект.
|   [void]fill<T>(array<T>: arr, T: value)
|   |   for i in range(len(arr))
|   |   |   arr[i] = value
