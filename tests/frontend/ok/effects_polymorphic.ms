// expect: ok
[void]apply(func<void>: action) @effects(action)
|   action()

[void]forward(func<void>: work) @effects(work)
|   apply(work)

[void]quiet() @pure
|   return

[void]loud()
|   echo("ok")

[void]silent() @effects()
|   forward(quiet)

[i32]main() @effects(io.stdout)
|   forward(loud)
|   apply([void]() -> echo("ok"))
|   return 0
