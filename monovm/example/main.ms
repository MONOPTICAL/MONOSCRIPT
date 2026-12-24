// Зовёт плагин tools.wasm. Сначала его надо собрать: ms plugin build tools.ms tools.c
use tools

[i32]main()
|   // unsafe не нужен: код плагина работает в песочнице и нашу память не видит
|   result<string> red = tools.paint("привет из плагина", 31)
|   if red.ok: echo(red.value)

|   // Функция на C вернула 1: такого цвета нет
|   result<string> wrong = tools.paint("x", 99)
|   echo(wrong.error + ", code " + wrong.code)

|   // Плагин упал, а программа живёт
|   result<void> crash = tools.crash(3)
|   echo(crash.error)

|   array<u8> data = [1, 2, 0, 6]
|   echo("average " + (tools.average(data)? else 0.0))
|   array<u8> back = tools.reverse(data)? else data
|   echo("reversed: first " + back[0] + ", length " + len(back))
|   return 0
