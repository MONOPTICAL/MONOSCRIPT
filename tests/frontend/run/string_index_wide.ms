// expect-output: 256
// expect-output: z
// expect-output: index 4294967295 out of bounds (len 256)
// expect-output: index 4294967296 out of bounds (len 256)
// expect-output: index -1 out of bounds (len 256)
// expect-output: index 0 out of bounds (len 0)
[i32]main()
|   string text = "az"
|   for i in range(7)
|   |   text = text + text
|   echo(cstr(len(text)))
|   u8 last = 255
|   echo(cstr(text[last]))
|   u32 high = 4294967295
|   i64 wide = 4294967296
|   i8 negative = -1
|   attempt
|   |   echo(cstr(text[high]))
|   panic info
|   |   echo(info.message)
|   attempt
|   |   echo(cstr(text[wide]))
|   panic info
|   |   echo(info.message)
|   attempt
|   |   echo(cstr(text[negative]))
|   panic info
|   |   echo(info.message)
|   string empty = ""
|   attempt
|   |   echo(cstr(empty[0]))
|   panic info
|   |   echo(info.message)
|   return 0
