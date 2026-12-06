// Структура внутри namespace с полем-enum по умолчанию: раньше кодген падал, потому что тело структуры
// генерировалось раньше констант enum ("could not generate a collection element")
// expect-output: 1 0
[enum]Kind
|   Null
|   Num

[namespace]lib
|   [struct]Value
|   |   Kind kind = Kind.Num
|   |   array<Value> items = []

[i32]main()
|   lib.Value v = lib.Value()
|   echo(cstr(v.kind) + " " + cstr(len(v.items)))
|   return 0
