// верно
[i1]isPrime(i32: n)
|   if n < 2 or n > 1000: return false
|   i32 d = 2
|   while d * d <= n
|   |   if n % d == 0: return false
|   |   d += 1
|   return true
[i32]main()
|   if isPrime(7): return 0
|   return 1
