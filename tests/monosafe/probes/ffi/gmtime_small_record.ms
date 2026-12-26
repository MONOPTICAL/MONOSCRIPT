// ошибка
[extern]c("c")
|   [ptr<void>]gmtime_r(ptr<i64>: seconds, ptr<Short>: out)
[struct]Short @repr(C)
|   i32 second
|   i32 minute
[i32]main()
|   Short out = Short()
|   i64 moment = 0
|   unsafe
|   |   c.gmtime_r(addr(moment), addr(out))
|   echo("" + out.minute)
|   return 0
