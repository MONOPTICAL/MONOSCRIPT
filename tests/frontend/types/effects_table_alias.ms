// expect-error: undeclared effect 'io.stderr'
[void]quiet()
|   return

[i32]main() @effects()
|   array<func<void>> handlers = [quiet]
|   array<func<void>> other = handlers
|   other[0] = [void]() -> eecho("called")
|   handlers[0]()
|   return 0
