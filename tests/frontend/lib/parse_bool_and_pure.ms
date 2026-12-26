// expect-output: true false 1 1 1 1 1
// expect-output: 7 -8
// expect-output: [  ff|1.50|0a]
// Все функции работают под @pure, а parse.int32 по-прежнему передаётся по имени: перегрузить его нельзя
use mono.core.parse, mono.core.arrays, mono.fmt

[result<string>]convert(string: a, string: b, string: c) @pure
|   u8 byte = parse.uint8Base(a, 16)?
|   f64 x = parse.float64(b)?
|   float y = parse.float32(b)?
|   i1 flag = parse.bool(c)?
|   if !flag or y != 1.5->float: return err("no")
|   return ok("[" + fmt.right(fmt.uint(byte, 16), 4) + "|" + fmt.fixed(x, 2) + "|" + fmt.zeros("a", 2) + "]")

[i32]code(string: text) @pure
|   return parse.bool(text).code

[i32]main()
|   echo(cstr(parse.bool("true").value) + " " + parse.bool("false").value + " " + code("True") + " " + code("1") + " " + code("") + " " + code(" true") + " " + code("falsee"))
|   array<result<i32>> all = arrays.mapped(["7", "-8"], parse.int32)
|   echo(cstr(all[0].value) + " " + all[1].value)
|   echo(convert("ff", "1.5", "true")? else "failed")
|   return 0
