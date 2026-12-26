// expect-error: 4: Unexpected character '−'
// Минус U+2212 раньше молча пропадал, и x становился 10
[i32]main()
|   x ^= 10 −3
|   return 0
