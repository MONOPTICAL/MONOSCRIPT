// верно
[i32]f(array<string>: parts)
|   if len(parts) < 2 or len(parts[1]) == 0: return 0
|   return parts[1][0]->i32 - 97
[i32]main()
|   return f(["x", "a"])
