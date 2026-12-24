// ошибка
[struct]H @repr(C)
|   u8 tag[4]
[i32]main()
|   H h = H()
|   i32 i = 4
|   h.tag[i] = 1
|   return 0
