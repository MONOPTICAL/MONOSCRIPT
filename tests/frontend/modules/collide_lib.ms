[i32]local1() @private
|   return 1
[i32]local2() @private
|   return 2
[i32]viaModule()
|   return local1() * 10 + local2()
