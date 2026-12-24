// expect-error: 4: Function 'tools.hidden' is private in module 'ns_scope_lib'
use ns_scope_lib
[i32]main()
|   func<i32, i32> f = tools.hidden
|   return f(1)
