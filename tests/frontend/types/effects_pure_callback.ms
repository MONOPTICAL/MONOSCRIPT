// expect-error: requires @pure
[void]apply(@pure func<void>: f) @effects()
|   f()

[void]impure()
|   echo("oops")

[i32]main()
|   apply(impure)
|   return 0
