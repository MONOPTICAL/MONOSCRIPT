// Зовёт плагин tools.wasm. Сначала его надо собрать: ms plugin build tools.ms tools.c
use tools

[i32]main()
|   // unsafe не нужен: код плагина работает в песочнице и нашу память не видит
|   result<string> red = tools.paint("привет из плагина", 31)
|   if red.ok: echo(red.value)

|   // Функция на C вернула NULL: такого цвета нет
|   result<string> wrong = tools.paint("x", 99)
|   echo(wrong.error)

|   // Плагин упал, а программа живёт
|   result<i32> crash = tools.crash(3)
|   echo(crash.error)

|   array<i32> numbers = [1, 2, 0, 6]
|   echo("average " + (tools.average(numbers, len(numbers))? else 0.0))

|   // Плагин меняет массив на месте, как и любая функция на C
|   array<u8> data = [1, 2, 0, 6]
|   tools.reverse(data, len(data))? else: echo(error.error); return 1
|   echo("reversed: first " + data[0] + ", length " + len(data))
|   return 0
