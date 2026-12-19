// expect-error: Pure function cannot call impure function: c.strlen
// Без @pure у объявления extern-функцию из чистой функции звать нельзя
[extern]c("c")
|   [usize]strlen(cstr: text)

[i32]size(string: text) @pure
|   unsafe
|   |   return c.strlen(text)->i32

[i32]main()
|   return size("abc")
