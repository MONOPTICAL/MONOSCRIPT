// expect-output: outer
// expect-output: 31
// expect-output: int 4 string s
// expect-output: cba 4.0
// Функция namespace по имени: без alias короткое имя, с alias своё. Приватный помощник внутри работает
use nslib -> ns.outer, nslib -> ns.show : describe
use mono.core.strings -> strings.reverse : rev, mono.core.math -> math.sqrt

[i32]main()
|   echo(cstr(outer(3)))
|   echo(describe(4) + " " + describe("s"))
|   echo(rev("abc") + " " + cstr(sqrt(16.0)))
|   return 0
