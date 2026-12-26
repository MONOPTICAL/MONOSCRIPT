// ошибка
[extern]c("c")
|   [ptr<void>]gmtime_r(ptr<i32>: seconds, ptr<i32>: out)
[i32]main()
|   array<i32> out = []
|   resize(out, 14)
|   i32 moment = 0
|   unsafe
|   |   c.gmtime_r(addr(moment), data(out))
|   echo("" + out[0])
|   return 0
