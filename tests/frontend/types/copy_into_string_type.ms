// expect-error: source of type array<u8>
[i32]main()
|   array<u8> a = make<u8>(3)
|   copyInto(a, 0, "abc")
|   return 0
