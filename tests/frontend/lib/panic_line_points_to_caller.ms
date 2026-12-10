// expect-runtime-error: clamp: lo > hi at line 9
// Паника внутри mono.* показывает строку вызова в файле пользователя, а не строку в math.ms
use
|> mono.core.math

[i32]main()
|   echo("a")
|   echo("b")
|   math.clamp(5, 10, 1)
|   return 0
