// expect-error: undeclared effect 'state.read'
i32 counter = 42
[i32]main() @effects()
|   return counter
