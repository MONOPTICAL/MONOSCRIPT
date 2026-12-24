// expect-output: 6 4 1
// Значение чужого типа работает без use: он нужен там, где пишется имя tools. Имена верхнего enum общие
use ns_scope_mid
use ns_scope_enum_lib
use ns_scope_lib -> tools.half

[i32]main()
|   echo(cstr(makeItem().twice()) + " " + half(8) + " " + (ScopeColor.Blue->i32))
|   return 0
