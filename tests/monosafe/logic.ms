[i32]clamp(i32: x, i32: lo, i32: hi)
|   requires lo <= hi
|   ensures result >= lo and result <= hi
|   if x < lo: return lo
|   if x > hi: return hi
|   result ^= x
|   return result

[i32]main()
|   return clamp(0, 0, 1)
