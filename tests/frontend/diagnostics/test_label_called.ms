// expect-error: 6: Test t cannot be called
[void]t() @test
|   echo("x")

[i32]main()
|   t()
|   return 0
