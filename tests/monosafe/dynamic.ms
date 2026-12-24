[string]input(i32: n)
|   if n > 5: return "text"
|   return ""

[i32]read(string: text)
|   requires len(text) > 0
|   return len(text)

[i32]main()
|   return read(input(1))
