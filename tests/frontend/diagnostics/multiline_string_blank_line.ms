// expect-error: 6: A multi-line string continues only on the very next line
[i32]main()
|   string s =
|   |   \\one

|   |   \\two
|   return 0
