// expect-error: Pure function cannot call impure function
[i32]dirty(i32: x)
|   echo(cstr(x))
|   return x

[i32]clean(i32: x) @pure
|   return x |> dirty

[i32]main()
|   return clean(1)
