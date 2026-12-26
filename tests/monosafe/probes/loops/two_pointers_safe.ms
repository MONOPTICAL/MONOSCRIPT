// верно
[i1]palindrome(string: s)
|   i32 i = 0
|   i32 j = len(s) - 1
|   while i < j
|   |   if s[i] != s[j]: return false
|   |   i += 1
|   |   j -= 1
|   return true
[i32]main()
|   if palindrome("aba"): return 0
|   return 1
