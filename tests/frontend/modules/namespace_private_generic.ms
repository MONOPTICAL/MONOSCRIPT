// expect-error: 4: Function 'tools.inner' is private in module 'ns_scope_lib'
use ns_scope_lib
[i32]main()
|   return tools.inner(1)
