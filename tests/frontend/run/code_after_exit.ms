// Код после return, break и continue не выполняется и не портит то, что вернули
// expect-output: 5 5 5 5 5
// expect-output: loop 012
// expect-output: stop 0
// expect-output: finally
// expect-output: 5 8 7
[i32]second(i32: x)
|   return 5
|   return 6

[i32]branch(i32: x)
|   return 5
|   if x == 1: return 6
|   return 7

[i32]index(array<i32>: x)
|   return 5
|   return x[9]

[i32]panics(i32: x)
|   if x == 1
|   |   return 5
|   |   panic("after return")
|   return 6

[i32]both(i32: x)
|   if x == 1: return 5
|   else: return 6
|   panic("after both")

[void]nothing()
|   return
|   panic("after empty return")

[i32]cleanup()
|   attempt
|   |   return 5
|   |   panic("after return in attempt")
|   finally
|   |   echo("finally")
|   return 6

[result<i32>]broken()
|   return err("no")

[i32]handler()
|   i32 x = broken()? else: return 8; return 9
|   return x

[i32]main()
|   nothing()
|   echo(cstr(second(1)) + " " + branch(1) + " " + index([1]) + " " + panics(1) + " " + both(1))
|   string seen = ""
|   for i in range(3)
|   |   seen += cstr(i)
|   |   continue
|   |   panic("after continue")
|   echo("loop " + seen)
|   seen = ""
|   for i in range(3)
|   |   seen += cstr(i)
|   |   break
|   |   panic("after break")
|   echo("stop " + seen)
|   func<i32> seven = [i32]():
|   |   return 7
|   |   panic("after return in lambda")
|   echo(cstr(cleanup()) + " " + handler() + " " + seven())
|   return 0
|   panic("after return in main")
