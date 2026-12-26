// expect-output: true -5 -5 -2.5
// expect-output: negative
// expect-output: 3
// expect-output: error: broken
// ! и - перед f()? применяются к значению внутри result, а ошибка по-прежнему уходит наверх
[result<i1>]flag(i1: value)
|   return ok(value)

[result<i32>]number(i32: value)
|   if value == 0: return err("broken")
|   return ok(value)

[result<f64>]half()
|   return ok(2.5)

[result<void>]run()
|   i64 wide = -number(5)?->i64
|   echo(cstr(!flag(false)?) + " " + cstr(-number(5)?) + " " + cstr(wide) + " " + cstr(-half()?))
|   if !flag(false)? and -(number(1)? else 0) < 0: echo("negative")
|   i32 turns = 0
|   while !flag(turns == 3)?
|   |   turns += 1
|   echo(cstr(turns))
|   echo(cstr(-number(0)?))
|   return ok()

[i32]main()
|   run()? else: echo("error: " + error.error); return 0
|   return 1
