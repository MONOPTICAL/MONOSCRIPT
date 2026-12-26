// expect-output: ok
// sortWith и sortBy на всех длинах до 200: порядок, устойчивость и ни одного потерянного элемента
use mono.core.arrays

[struct]Row
|   i32 k = 0
|   i32 n = 0

[void]verify(array<Row>: rows, i32: count)
|   if len(rows) != count: panic("length changed")
|   array<i1> seen = make<i1>(count)
|   for i in range(count)
|   |   if seen[rows[i].n]: panic("duplicated")
|   |   seen[rows[i].n] = true
|   |   if i > 0
|   |   |   Row a = rows[i - 1]
|   |   |   Row b = rows[i]
|   |   |   if a.k > b.k or (a.k == b.k and a.n > b.n): panic("wrong order at length " + count)

[i32]main()
|   i64 x = 7
|   array<i32> spreads = [1, 5, 100]
|   for n in range(200)
|   |   for kinds in spreads
|   |   |   array<Row> a = []
|   |   |   for i in range(n)
|   |   |   |   x = (x * 1103515245 + 12345) % 2147483648
|   |   |   |   Row r = Row()
|   |   |   |   r.k = (x / 65536 % kinds)->i32
|   |   |   |   r.n = i
|   |   |   |   push(a, r)
|   |   |   array<Row> b = copy(a)
|   |   |   arrays.sortWith(a, [i1](Row: p, Row: q) -> p.k < q.k)
|   |   |   verify(a, n)
|   |   |   arrays.sortBy(b, [string](Row: p) -> "" + (p.k + 100))
|   |   |   verify(b, n)
|   echo("ok")
|   return 0
