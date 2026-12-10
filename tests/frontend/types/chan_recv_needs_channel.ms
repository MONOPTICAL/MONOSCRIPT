// expect-error: recv expects a channel, got array<i32>
[i32]main()
|   array<i32> a = [1]
|   i32 x = recv(a)
|   return x
