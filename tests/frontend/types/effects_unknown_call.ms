// expect-error: undeclared effect 'unknown'
[i32]run(array<func<i32>>: callbacks) @effects()
|   return callbacks[0]()

[i32]main()
|   return 0
