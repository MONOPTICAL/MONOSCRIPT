// expect-error: 1: Namespace 'tools' is not imported in this module
// Модуль без use раньше собирался, если ns_scope_lib импортировал главный файл
use ns_scope_lib, ns_scope_type_lib
[i32]main()
|   return leaky(tools.Item())
