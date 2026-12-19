[string]input()
|   return ""

[i32]read(string: text)
|   requires len(text) > 0
|   return len(text)

[i32]main()
|   return read(input())
