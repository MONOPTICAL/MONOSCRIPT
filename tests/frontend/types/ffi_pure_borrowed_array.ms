// expect-error: Pure function cannot create a new reference
// Указатель внутрь аргумента дал бы C-коду писать в чужой массив
[extern]c("c")
|   [ptr<void>]memset(ptr<void>: dst, i32: value, usize: n) @pure

[void]wipe(array<u8>: bytes) @pure
|   unsafe
|   |   c.memset(data(bytes), 0, len(bytes)->usize)

[i32]main()
|   array<u8> b = [1, 2]
|   wipe(b)
|   return 0
