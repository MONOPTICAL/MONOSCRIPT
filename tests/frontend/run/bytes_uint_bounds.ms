// expect-output: write past the end: bytes: number out of bounds
// expect-output: write one byte past: bytes: number out of bounds
// expect-output: write negative offset: bytes: number out of bounds
// expect-output: write negative size: bytes: number out of bounds
// expect-output: read past the end: bytes: number out of bounds
// expect-output: read size over 8: bytes: number out of bounds
// expect-output: append negative size: bytes: number out of bounds
// expect-output: 4 1027
// Нативные функции сами проверяют границы: их можно позвать и мимо bytes.ms
[i32]main()
|   array<u8> a = [1, 2, 3, 4]
|   array<u8> big = ms_bytes_zeroed(16)
|   attempt
|   |   ms_bytes_write_uint(a, 100000000, 8, 0->u64, true)
|   |   echo("write past the end: not caught")
|   panic info
|   |   echo("write past the end: " + info.message)
|   attempt
|   |   ms_bytes_write_uint(a, 1, 4, 0->u64, true)
|   |   echo("write one byte past: not caught")
|   panic info
|   |   echo("write one byte past: " + info.message)
|   attempt
|   |   ms_bytes_write_uint(a, -1, 2, 0->u64, true)
|   |   echo("write negative offset: not caught")
|   panic info
|   |   echo("write negative offset: " + info.message)
|   attempt
|   |   ms_bytes_write_uint(a, 0, -1, 0->u64, true)
|   |   echo("write negative size: not caught")
|   panic info
|   |   echo("write negative size: " + info.message)
|   attempt
|   |   _ ^= ms_bytes_read_uint(a, 3, 2, true)
|   |   echo("read past the end: not caught")
|   panic info
|   |   echo("read past the end: " + info.message)
|   attempt
|   |   _ ^= ms_bytes_read_uint(big, 0, 9, true)
|   |   echo("read size over 8: not caught")
|   panic info
|   |   echo("read size over 8: " + info.message)
|   attempt
|   |   ms_bytes_append_uint(a, -2, 0->u64, true)
|   |   echo("append negative size: not caught")
|   panic info
|   |   echo("append negative size: " + info.message)
|   ms_bytes_write_uint(a, 2, 2, 1027->u64, true)
|   echo(cstr(len(a)) + " " + cstr(ms_bytes_read_uint(a, 2, 2, true)))
|   return 0
