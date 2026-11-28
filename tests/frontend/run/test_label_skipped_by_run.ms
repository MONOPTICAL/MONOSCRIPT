// expect-output: main runs
[void]skipped() @test
|   echo("test must not run")

[i32]main()
|   echo("main runs")
|   return 0
