// Sorting, searching and transforming arrays. Functions change the array in place only where it is said so
[namespace]arrays
|   // Swaps the elements at indexes i and j in place. A wrong index panics
|   [void]swapInArray<T, Q>(array<Q>: arr, T: i, T: j)
|   |   // Потому что у нас тут д0хуя питон, то литералы передаются по значению, а не по ссылке
|   |   // Поэтому н1хуя через swap обычные переменные не сработают
|   |   // Нужно менять элементы массива напрямую который кстати вот приколь передаётся по ссылке
|   |   if i->i64 < 0 or i->i64 >= len(arr): panic("index " + i + " out of bounds (len " + len(arr) + ")")
|   |   if j->i64 < 0 or j->i64 >= len(arr): panic("index " + j + " out of bounds (len " + len(arr) + ")")
|   |   Q tmp = arr[i]
|   |   arr[i] = arr[j]
|   |   arr[j] = tmp
|   
|   // Вставками: на коротких кусках быстрее quicksort
|   [void]insertionSort<T>(array<T>: arr, i32: lo, i32: hi) @private
|   |   requires lo >= 0 and hi < len(arr)
|   |   for i in range(lo, hi)
|   |   |   T value = arr[i + 1]
|   |   |   i32 j = i
|   |   |   while j >= lo and arr[j] > value
|   |   |   |   arr[j + 1] = arr[j]
|   |   |   |   j = j - 1
|   |   |   arr[j + 1] = value
|   
|   // Делит [lo, hi] по опорному элементу из середины и отвечает, где кончается левая часть: в ней всё не больше опорного,
|   // правее всё не меньше. Границы у внутренних циклов на случай, если < и > у элементов противоречат друг другу
|   [i32]partition<T>(array<T>: arr, i32: lo, i32: hi) @private
|   |   requires lo >= 0 and lo < hi and hi < len(arr)
|   |   ensures result >= lo and result <= hi
|   |   T pivot = arr[lo + (hi - lo) / 2]
|   |   i32 i = lo
|   |   i32 j = hi
|   |   while i <= j
|   |   |   while i < hi and arr[i] < pivot
|   |   |   |   i = i + 1
|   |   |   while j > lo and arr[j] > pivot
|   |   |   |   j = j - 1
|   |   |   if i <= j
|   |   |   |   T moved = arr[i]
|   |   |   |   arr[i] = arr[j]
|   |   |   |   arr[j] = moved
|   |   |   |   i = i + 1
|   |   |   |   j = j - 1
|   |   if j < lo: return lo
|   |   return j
|
|   // Quicksort на [lo, hi]: рекурсия в меньшую часть, большая крутится в цикле, поэтому глубина стека не больше log2(n)
|   [void]quickSort<T>(array<T>: arr, i32: lo, i32: hi) @private
|   |   requires lo >= 0 and hi < len(arr)
|   |   while lo < hi and hi - lo > 16
|   |   |   i32 middle = partition(arr, lo, hi)
|   |   |   if middle - lo < hi - middle
|   |   |   |   quickSort(arr, lo, middle)
|   |   |   |   lo = middle + 1
|   |   |   else
|   |   |   |   quickSort(arr, middle + 1, hi)
|   |   |   |   hi = middle
|   |   insertionSort(arr, lo, hi)
|   
|   // Sorts in place in ascending order. O(n log n) on average, not stable: use sortWith or sortBy when equal elements must keep their
|   // order
|   [void]sort<T>(array<T>: arr)
|   |   if len(arr) <= 1
|   |   |   return null
|   |   quickSort(arr, 0, len(arr) - 1)
|   
|   // A new array in ascending order. The original does not change
|   [array<T>]sorted<T>(array<T>: arr)
|   |   array<T> result = copy(arr)
|   |   sort(result)
|   |   return result
|   
|   // How many elements are equal to value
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
|   // The index of the first element equal to value, or -1
|   [i32]indexOf<T>(array<T>: arr, T: value) @pure
|   |   
|   |   for i in range(len(arr))
|   |   |   if arr[i] == value
|   |   |   |   return i
|   |   |   
|   |   
|   |   return -1
|   
|   // A new array with f(x) for every element
|   [array<Q>]mapped<T, Q>(array<T>: arr, func: f(T: x) -> Q)
|   |   ensures len(arr) == old(len(arr))
|   |   array<Q> result = []
|   |   for i in arr
|   |   |   push(result, f(i))
|   |   
|   |   return result
|   
|   // A new array with the elements for which f returned true
|   [array<T>]filter<T>(array<T>: arr, func: f(T: x) -> i1)
|   |   ensures len(arr) == old(len(arr))
|   |   array<T> result = []
|   |   for i in arr
|   |   |   if f(i)
|   |   |   |   push(result, i)
|   |   
|   |   return result
|   
|   // Reverses the array in place
|   [void]reverse<T>(array<T>: arr)
|   |   i32 n = len(arr)
|   |   for i in range(n / 2)
|   |   |   T first = arr[i]
|   |   |   arr[i] = arr[n - i - 1]
|   |   |   arr[n - i - 1] = first
|   
|   // A new array in reverse order. The original does not change
|   [array<T>]reversed<T>(array<T>: arr)
|   |   array<T> result = []
|   |   for i in range(len(arr))
|   |   |   push(result, arr[len(arr) - 1 - i])
|   |   
|   |   return result
|   
|   // A copy of the elements from start up to but not including end. Wrong bounds give an empty array
|   [array<T>]slice<T>(array<T>: arr, i32: start, i32: end)
|   |   array<T> result = []
|   |   if start >= end or start < 0 or end > len(arr)
|   |   |   return result
|   |   for i in range(start, end)
|   |   |   push(result, arr[i])
|   |   
|   |   return result
|   
|   // Whether the array has an element equal to element. O(n), for many lookups use a set
|   [i1]contains<T>(array<T>: arr, T: element) @pure
|   |   for i in arr
|   |   |   if i == element
|   |   |   |   return true
|   |   
|   |   return false
|   
|   // The largest element. An empty array panics
|   [T]max<T>(array<T>: arr) @pure
|   |   if len(arr) == 0: panic("max of an empty array")
|   |   T result = arr[0]
|   |   for i in arr
|   |   |   if i > result
|   |   |   |   result = i
|   |   |   
|   |   
|   |   return result
|   
|   // The smallest element. An empty array panics
|   [T]min<T>(array<T>: arr) @pure
|   |   if len(arr) == 0: panic("min of an empty array")
|   |   T result = arr[0]
|   |   for i in arr
|   |   |   if i < result
|   |   |   |   result = i
|   |   |   
|   |   
|   |   return result
|   
|   // Removes the element at index and shifts the rest to the left. A wrong index panics
|   [void]removeAt<T>(array<T>: arr, i32: index)
|   |   ensures len(arr) == old(len(arr)) - 1
|   |   if index < 0 or index >= len(arr): panic("index " + index + " out of bounds (len " + len(arr) + ")")
|   |   for i in range(index, len(arr) - 1)
|   |   |   arr[i] = arr[i + 1]
|   |   
|   |   pop(arr)
|   
|   // Inserts element before index and shifts the rest to the right. index equal to len(arr) adds to the end, any other index outside the
|   // array panics
|   [void]insert<T>(array<T>: arr, i32: index, T: element)
|   |   ensures len(arr) == old(len(arr)) + 1
|   |   if index < 0 or index > len(arr): panic("index " + index + " out of bounds (len " + len(arr) + ")")
|   |   if len(arr) == 2147483647: panic("the array is full")
|   |   push(arr, element)
|   |   for k in range(len(arr) - 1 - index)
|   |   |   i32 i = len(arr) - 1 - k
|   |   |   arr[i] = arr[i - 1]
|   |   
|   |   arr[index] = element
|   
|   // The sum of the elements as i64, 0 for an empty array
|   [i64]sum<T>(array<T>: arr) @pure
|   |   i64 result = 0
|   |   for i in arr
|   |   |   result = result + i
|   |   
|   |   return result
|   
|   // Removes all elements
|   [void]clear<T>(array<T>: arr)
|   |   while len(arr) > 0
|   |   |   pop(arr)
|
|   // Sets every element to value. Elements of a reference type will all refer to the same object
|   [void]fill<T>(array<T>: arr, T: value)
|   |   for i in range(len(arr))
|   |   |   arr[i] = value
|
|   // ---------- Поиск в отсортированном массиве ----------
|   // Массив должен идти по возрастанию, иначе ответ не значит ничего. Все три за O(log n).
|   // Сумма lo + hi бывает больше 2^31 - 1, но в u32 помещается всегда
|
|   // For a sorted array: the first index whose element is not less than value, len(arr) if there is none.
|   // Inserting value there keeps the order. O(log n)
|   [i32]lowerBound<T>(array<T>: arr, T: value) @pure
|   |   ensures result >= 0 and result <= len(arr)
|   |   i32 lo = 0
|   |   i32 hi = len(arr)
|   |   while lo < hi
|   |   |   i32 mid = ((lo + hi)->u32 / 2)->i32
|   |   |   if arr[mid] < value: lo = mid + 1
|   |   |   else: hi = mid
|   |   return lo
|
|   // For a sorted array: the first index whose element is greater than value, len(arr) if there is none.
|   // upperBound - lowerBound is the number of elements equal to value. O(log n)
|   [i32]upperBound<T>(array<T>: arr, T: value) @pure
|   |   ensures result >= 0 and result <= len(arr)
|   |   i32 lo = 0
|   |   i32 hi = len(arr)
|   |   while lo < hi
|   |   |   i32 mid = ((lo + hi)->u32 / 2)->i32
|   |   |   if arr[mid] > value: hi = mid
|   |   |   else: lo = mid + 1
|   |   return lo
|
|   // For a sorted array: the index of the first element equal to value, or -1. O(log n)
|   [i32]binarySearch<T>(array<T>: arr, T: value) @pure
|   |   i32 at = lowerBound(arr, value)
|   |   if at < len(arr) and arr[at] == value: return at
|   |   return -1
|
|   // ---------- Стабильная сортировка ----------
|   // Слияние: O(n log n) сравнений в любом случае и память ещё на n элементов.
|   // Стабильная: равные остаются в том порядке, в каком были. sort быстрее, но этого не обещает
|
|   // Sorts in place with your own order, stable, O(n log n). less(a, b) tells whether a goes before b and must return false for equal
|   // elements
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
|   |   array<T> left = copy(arr)
|   |   i32 width = 8
|   |   while width < n
|   |   |   mergeAll(arr, left, width, less)
|   |   |   if width > n - width: return
|   |   |   width = width + width
|
|   // Один проход: сливает попарно упорядоченные куски длины size. Последний кусок бывает короче
|   [void]mergeAll<T>(array<T>: arr, array<T>: left, i32: size, func: less(T: a, T: b) -> i1) @private
|   |   requires size > 0 and size < len(arr) and size <= len(left)
|   |   i32 n = len(arr)
|   |   i32 mid = size
|   |   while mid < n
|   |   |   i32 hi = n
|   |   |   if n - mid > size: hi = mid + size
|   |   |   merge(arr, left, size, mid, hi, less)
|   |   |   if n - hi <= size: return
|   |   |   mid = hi + size
|
|   // Сливает соседние куски [mid - size, mid) и [mid, hi). Копируется только левый: запись его не догонит, перед b всегда
|   // свободно ровно столько мест, сколько осталось в left
|   [void]merge<T>(array<T>: arr, array<T>: left, i32: size, i32: mid, i32: hi, func: less(T: a, T: b) -> i1) @private
|   |   requires size > 0 and size <= mid
|   |   requires mid < hi and hi <= len(arr)
|   |   requires size <= len(left)
|   |   if !less(arr[mid], arr[mid - 1]): return // уже по порядку
|   |   for i in range(size)
|   |   |   left[i] = arr[mid - size + i]
|   |   i32 a = 0
|   |   i32 b = mid
|   |   for to in range(mid - size, hi)
|   |   |   if a >= size: return // остаток правого уже на месте
|   |   |   if b < hi and less(arr[b], left[a])
|   |   |   |   arr[to] = arr[b]
|   |   |   |   b += 1
|   |   |   else
|   |   |   |   arr[to] = left[a]
|   |   |   |   a += 1
|
|   // Sorts in place by key(x) in ascending order, stable. The key is computed once per element.
|   // For two keys sort twice: first by the second key, then by the first
|   [void]sortBy<T, K>(array<T>: arr, func: key(T: x) -> K)
|   |   ensures len(arr) == old(len(arr))
|   |   array<K> keys = []
|   |   for x in arr
|   |   |   push(keys, key(x))
|   |   i32 n = len(arr)
|   |   array<T> old = copy(arr)
|   |   array<K> oldKeys = copy(keys)
|   |   i32 width = 1
|   |   while width < n
|   |   |   mergeKeyed(arr, keys, old, oldKeys, width)
|   |   |   if width > n - width: return
|   |   |   width = width + width
|
|   // Один проход sortBy: сливает попарно куски длины size, элементы ходят вместе со своими ключами
|   [void]mergeKeyed<T, K>(array<T>: arr, array<K>: keys, array<T>: old, array<K>: oldKeys, i32: size) @private
|   |   requires size > 0 and size < len(arr)
|   |   requires len(keys) == len(arr) and len(old) == len(arr) and len(oldKeys) == len(arr)
|   |   i32 n = len(arr)
|   |   i32 mid = size
|   |   while mid < n
|   |   |   i32 hi = n
|   |   |   if n - mid > size: hi = mid + size
|   |   |   mergeOne(arr, keys, old, oldKeys, mid - size, mid, hi)
|   |   |   if n - hi <= size: return
|   |   |   mid = hi + size
|
|   // Сливает соседние куски [lo, mid) и [mid, hi). Как и в merge, копируется только левый
|   [void]mergeOne<T, K>(array<T>: arr, array<K>: keys, array<T>: old, array<K>: oldKeys, i32: lo, i32: mid, i32: hi) @private
|   |   requires lo >= 0 and lo < mid
|   |   requires mid < hi and hi <= len(arr)
|   |   requires len(keys) == len(arr) and len(old) == len(arr) and len(oldKeys) == len(arr)
|   |   if !(keys[mid] < keys[mid - 1]): return // уже по порядку
|   |   for i in range(lo, mid)
|   |   |   old[i] = arr[i]
|   |   |   oldKeys[i] = keys[i]
|   |   i32 a = lo
|   |   i32 b = mid
|   |   for to in range(lo, hi)
|   |   |   if a >= mid: return // остаток правого уже на месте
|   |   |   if b < hi and keys[b] < oldKeys[a]
|   |   |   |   arr[to] = arr[b]
|   |   |   |   keys[to] = keys[b]
|   |   |   |   b += 1
|   |   |   else
|   |   |   |   arr[to] = old[a]
|   |   |   |   keys[to] = oldKeys[a]
|   |   |   |   a += 1
|
|   // ---------- Обход с функцией, всё за O(n) ----------
|
|   // Combines all elements from left to right: f(f(f(start, a), b), c)
|   [A]fold<T, A>(array<T>: arr, A: start, func: f(A: acc, T: x) -> A)
|   |   A acc = start
|   |   for x in arr
|   |   |   acc = f(acc, x)
|   |   return acc
|
|   // Splits the elements by key(x). Keys go in the order they first appear, elements of a group in the order of the array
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
|   // The index of the first element for which f returned true, or -1
|   [i32]indexWhere<T>(array<T>: arr, func: f(T: x) -> i1)
|   |   for i in range(len(arr))
|   |   |   if f(arr[i]): return i
|   |   return -1
|
|   // Whether f returned true for at least one element. false for an empty array
|   [i1]any<T>(array<T>: arr, func: f(T: x) -> i1)
|   |   for x in arr
|   |   |   if f(x): return true
|   |   return false
|
|   // Whether f returned true for every element. true for an empty array
|   [i1]all<T>(array<T>: arr, func: f(T: x) -> i1)
|   |   for x in arr
|   |   |   if !f(x): return false
|   |   return true
