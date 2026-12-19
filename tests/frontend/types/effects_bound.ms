// expect-error: exceeds its effect bound
[void]apply(@effects(io.stdout) func<void>: action)
|   action()

[void]wrong()
|   eecho("oops")

[i32]main()
|   apply(wrong)
|   return 0
