// expect-output: ok
// Сортировка на всех длинах до 400 и на элементах, у которых < и > верны всегда
use mono.core.arrays
[struct]P
|   i32 k = 0
|   [i1]operator<(P: o)
|   |   return true
|   [i1]operator>(P: o)
|   |   return true
[i32]main()
|   i64 x = 7
|   for n in range(0, 400)
|   |   array<i32> a = []
|   |   array<string> s = []
|   |   array<f64> f = []
|   |   for i in range(n)
|   |   |   x = (x * 1103515245 + 12345) % 2147483648
|   |   |   push(a, (x / 65536 % 50)->i32)
|   |   |   push(s, "" + x)
|   |   |   push(f, x->f64 / 3.0)
|   |   map<i32, i32> counts = {}
|   |   for v in a
|   |   |   if has(counts, v): counts[v] = counts[v] + 1
|   |   |   else: counts[v] = 1
|   |   arrays.sort(a)
|   |   arrays.sort(s)
|   |   arrays.sort(f)
|   |   for i in range(1, n)
|   |   |   if a[i - 1] > a[i] or s[i - 1] > s[i] or f[i - 1] > f[i]: panic("wrong " + n)
|   |   for v in a
|   |   |   counts[v] = counts[v] - 1
|   |   for v in counts
|   |   |   if counts[v] != 0: panic("lost")
|   |   array<i32> r = arrays.reversed(a)
|   |   arrays.reverse(a)
|   |   for i in range(n)
|   |   |   if r[i] != a[i]: panic("reverse")
|   array<P> odd = []
|   for i in range(100)
|   |   push(odd, P())
|   arrays.sort(odd)
|   echo("ok")
|   return 0
