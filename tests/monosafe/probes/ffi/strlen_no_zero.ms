// ошибка
[extern]c("c")
|   [usize]strlen(ptr<u8>: text)
[i32]main()
|   array<u8> bytes = [65->u8, 66->u8]
|   unsafe
|   |   echo("" + c.strlen(data(bytes)))
|   return 0
