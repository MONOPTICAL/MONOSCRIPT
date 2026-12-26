// expect-output: 11 99
// Метод шаблона зовёт helper своего модуля, а не того, кто создал копию
use ns_scope_enum_lib

[i32]helper() @overwrite
|   return 99

[ScopeBag<i32>]make()
|   return ScopeBag()

[i32]main()
|   echo(cstr(make().f()) + " " + helper())
|   return 0
