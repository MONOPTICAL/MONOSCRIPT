// expect-runtime-error: max of an empty array
use mono.core.arrays

[i32]main()
|   array<i32> a = []
|   echo(cstr(arrays.max(a)))
|   return 0
