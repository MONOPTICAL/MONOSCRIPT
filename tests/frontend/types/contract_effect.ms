// expect-error: Pure function cannot call impure function
[i1]effect()
|   echo("side effect")
|   return true

[i32]main()
|   requires effect()
|   return 0
