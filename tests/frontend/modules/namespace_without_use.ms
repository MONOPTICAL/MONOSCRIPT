// expect-error: 6: Namespace 'tools' is not imported in this module
// ns_scope_mid импортирует ns_scope_lib, но этому файлу его namespace от этого не виден
use ns_scope_mid
[i32]main()
|   i32 x = makeItem().x
|   return tools.half(x)
