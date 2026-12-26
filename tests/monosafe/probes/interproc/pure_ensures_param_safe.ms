// верно
[i32]clampi(i32: x, i32: n) @pure
|   requires n > 0
|   ensures result >= 0 and result < n
|   if x < 0: return 0
|   if x >= n: return n - 1
|   return x
[i32]main()
|   array<i32> b = [0, 1, 2]
|   return b[clampi(9, len(b))] - 2
