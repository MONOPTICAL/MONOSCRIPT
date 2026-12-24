// expect-output: 7 global
// Внутри json.Value.asInt есть своя x. Глобальная x из этого файла подменяла её, и компилятор падал
use mono.json

x ^= "global"

[i32]main()
|   v ^= json.parse("7.0")? else: return 1
|   i64 n = v.asInt()? else: return 2
|   echo(cstr(n) + " " + x)
|   return 0
