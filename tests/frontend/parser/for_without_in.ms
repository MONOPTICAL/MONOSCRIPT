// expect-error: 4: Expected 'in' in for: for x in items
[i32]main()
|   array<i32> items = [1]
|   for x while items
|   |   echo(cstr(x))
|   return 0
