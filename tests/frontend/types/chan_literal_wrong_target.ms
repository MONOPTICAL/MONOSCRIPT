// expect-error: chan() can only be used where a chan<T> is expected
[i32]size(array<i32>: a)
|   return len(a)

[i32]main()
|   return size(chan(4))
