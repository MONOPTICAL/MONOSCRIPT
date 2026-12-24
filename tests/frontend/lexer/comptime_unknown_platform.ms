// expect-error: 3: Unknown platform 'linxu'
[i32]main()
|   comptime if target.os == "linxu"
|   |   echo("a")
|   return 0
