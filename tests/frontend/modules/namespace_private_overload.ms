// expect-error: 5: Function 'tools.over' is private in module 'ns_scope_lib'
// Перегрузка для string открыта, для i32 нет
use ns_scope_lib
[i32]main()
|   return tools.over(1)
