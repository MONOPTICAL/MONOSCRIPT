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
|
|   // ---------- Поиск в отсортированном массиве ----------
|   // Массив должен идти по возрастанию, иначе ответ не значит ничего. Все три за O(log n)
|
|   // Первое место, где элемент не меньше value: сюда можно вставить value, не нарушив порядок. Может быть len(arr)
|   [i32]lowerBound<T>(array<T>: arr, T: value) @pure
|   |   i32 lo = 0
|   |   i32 hi = len(arr)
|   |   while lo < hi
|   |   |   i32 mid = lo + (hi - lo) / 2
|   |   |   if arr[mid] < value: lo = mid + 1
|   |   |   else: hi = mid
|   |   return lo
|
|   // Первое место, где элемент больше value. upperBound - lowerBound это число элементов, равных value
|   [i32]upperBound<T>(array<T>: arr, T: value) @pure
|   |   i32 lo = 0
|   |   i32 hi = len(arr)
|   |   while lo < hi
|   |   |   i32 mid = lo + (hi - lo) / 2
|   |   |   if arr[mid] > value: hi = mid
|   |   |   else: lo = mid + 1
|   |   return lo
|
|   // Индекс первого элемента, равного value, или -1
|   [i32]binarySearch<T>(array<T>: arr, T: value) @pure
|   |   i32 at = lowerBound(arr, value)
|   |   if at < len(arr) and arr[at] == value: return at
|   |   return -1
|
|   // ---------- Стабильная сортировка ----------
|   // Слияние: O(n log n) сравнений в любом случае и память ещё на n элементов.
|   // Стабильная: равные остаются в том порядке, в каком были. sort быстрее, но этого не обещает
|
|   // Сортирует на месте. less(a, b) отвечает, должен ли a стоять раньше b; для равных обязана вернуть false
|   [void]sortWith<T>(array<T>: arr, func: less(T: a, T: b) -> i1)
|   |   i32 n = len(arr)
|   |   i32 start = 0
|   |   while start < n
|   |   |   i32 end = n
|   |   |   if n - start > 8: end = start + 8
|   |   |   for i in range(start + 1, end)
|   |   |   |   T value = arr[i]
|   |   |   |   i32 j = i - 1
|   |   |   |   while j >= start
|   |   |   |   |   if !less(value, arr[j]): break
|   |   |   |   |   arr[j + 1] = arr[j]
|   |   |   |   |   j -= 1
|   |   |   |   arr[j + 1] = value
|   |   |   start = end
|   |   if n <= 8: return
|   |   array<T> left = []
|   |   i64 width = 8
|   |   while width < n->i64
|   |   |   i64 lo = 0
|   |   |   while lo + width < n->i64
|   |   |   |   i64 hi = lo + width * 2
|   |   |   |   if hi > n->i64: hi = n->i64
|   |   |   |   merge(arr, left, lo->i32, (lo + width)->i32, hi->i32, less)
|   |   |   |   lo = hi
|   |   |   width = width * 2
|
|   // Сливает соседние куски [lo, mid) и [mid, hi). Копируется только левый: запись его не догонит
|   [void]merge<T>(array<T>: arr, array<T>: left, i32: lo, i32: mid, i32: hi, func: less(T: a, T: b) -> i1) @private
|   |   if !less(arr[mid], arr[mid - 1]): return // уже по порядку
|   |   while len(left) < mid - lo
|   |   |   push(left, arr[lo])
|   |   for i in range(mid - lo)
|   |   |   left[i] = arr[lo + i]
|   |   i32 a = 0
|   |   i32 b = mid
|   |   i32 to = lo
|   |   while a < mid - lo
|   |   |   i1 right = false
|   |   |   if b < hi: right = less(arr[b], left[a])
|   |   |   if right
|   |   |   |   arr[to] = arr[b]
|   |   |   |   b += 1
|   |   |   else
|   |   |   |   arr[to] = left[a]
|   |   |   |   a += 1
|   |   |   to += 1
|
|   // Сортирует на месте по возрастанию key(x). Ключ считается один раз для каждого элемента.
|   // Для двух ключей сортируй дважды: сначала по второму, потом по первому
|   [void]sortBy<T, K>(array<T>: arr, func: key(T: x) -> K)
|   |   array<K> keys = []
|   |   array<i32> order = []
|   |   for i in range(len(arr))
|   |   |   push(keys, key(arr[i]))
|   |   |   push(order, i)
|   |   sortWith(order, [i1](i32: a, i32: b) -> keys[a] < keys[b])
|   |   array<T> old = copy(arr)
|   |   for i in range(len(order))
|   |   |   arr[i] = old[order[i]]
|
|   // ---------- Обход с функцией, всё за O(n) ----------
|
|   // Свёртка слева: f(f(f(start, a), b), c)
|   [A]fold<T, A>(array<T>: arr, A: start, func: f(A: acc, T: x) -> A)
|   |   A acc = start
|   |   for x in arr
|   |   |   acc = f(acc, x)
|   |   return acc
|
|   // Делит элементы по ключу. Ключи идут в порядке первого появления, элементы группы в порядке массива
|   [map<K, array<T>>]groupBy<T, K>(array<T>: arr, func: key(T: x) -> K)
|   |   map<K, array<T>> groups = {}
|   |   for x in arr
|   |   |   K k = key(x)
|   |   |   if !has(groups, k)
|   |   |   |   array<T> fresh = []
|   |   |   |   groups[k] = fresh
|   |   |   push(groups[k], x)
|   |   return groups
|
|   // Индекс первого элемента, для которого f вернула true, или -1
|   [i32]indexWhere<T>(array<T>: arr, func: f(T: x) -> i1)
|   |   for i in range(len(arr))
|   |   |   if f(arr[i]): return i
|   |   return -1
|
|   // Пустой массив: any даёт false, all даёт true
|   [i1]any<T>(array<T>: arr, func: f(T: x) -> i1)
|   |   for x in arr
|   |   |   if f(x): return true
|   |   return false
|
|   [i1]all<T>(array<T>: arr, func: f(T: x) -> i1)
|   |   for x in arr
|   |   |   if !f(x): return false
|   |   return true
