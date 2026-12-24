// Берёт из модуля money только нужное, одно имя меняет на своё
use
|> money -> parseMoney
|> money -> share
|> money -> show : pretty

[i32]main()
|   bill ^= parseMoney("100.00")? else: echo(error.error); return 1
|   echo("bill " + pretty(bill, "EUR"))
|   for part in share(bill, 3)
|   |   echo("  each pays " + pretty(part))

|   wrong ^= parseMoney("a lot")
|   echo("wrong input: " + wrong.error)
|   return 0
