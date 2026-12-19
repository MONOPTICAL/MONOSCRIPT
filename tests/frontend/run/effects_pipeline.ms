// expect-output: hello
[void]show(string: text) @effects(io.stdout)
|   echo(text)

[void]apply(func<string, void>: action, string: text) @effects(action)
|   text |> action

[i32]main() @strict @effects(io.stdout)
|   apply(show, "hello")
|   return 0
