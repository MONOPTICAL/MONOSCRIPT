// expect-error: 6: Collection literal cannot initialize variable 'a' of type P
[struct]P
|   i32 age = 1

[i32]main()
|   P a = {"age": 2}
|   return a.age
