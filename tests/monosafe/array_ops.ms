[void]append(array<i32>: a, i32: x)
|   requires len(a) < 2147483647
|   ensures len(a) == old(len(a)) + 1
|   push(a,x)

[i32]main()
|   array<i32> a = [2,3]
|   array<i32> b = make<i32>(0, 2)
|   reserve(b,4)
|   resize(b,2)
|   copyInto(b,0,a,0,len(a))
|   push(b,4)
|   n ^= pop(b)
|   append(b,n)
|   return 0
