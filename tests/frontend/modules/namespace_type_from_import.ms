// expect-output: array
// Модуль, который импортируют, проверяется первым. Раньше порядок был случайным: Unknown type: json.Value
use mono.json
use json_type_lib

[i32]main()
|   echo(fetch().value.typeName())
|   return 0
