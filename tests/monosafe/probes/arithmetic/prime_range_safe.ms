// верно
[i1]isPrime(i32: n)
|   if n < 2: return false
|   for d in range(2, n)
|   |   if n % d == 0: return false
|   return true
[i32]main()
|   if isPrime(7): return 0
|   return 1
