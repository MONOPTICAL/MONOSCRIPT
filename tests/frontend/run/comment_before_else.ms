// expect-output: two
// expect-output: other
// expect-output: inner
// expect-output: caught
// expect-output: done
// Комментарий и пустая строка между ветками ничего не меняют
[void]name(i32: x)
|   if x == 1
|   |   echo("one")
|   // про двойку
|   else if x == 2
|   |   echo("two")
|   |   // внутри ветки
// у самого края

|
|   else
|   |   echo("other")

[i32]main()
|   name(2)
|   name(3)
|   if true
|   |   if false
|   |   |   echo("no")
|   |   // этот else у внутреннего if
|   |   else
|   |   |   echo("inner")
|   // после if просто комментарий
|   attempt
|   |   panic("x")
|   // перед обработчиком
|   panic info
|   |   echo("caught")
|   /* и такой */
|   finally
|   |   echo("done")
|   return 0
