// expect-output: [ab   ][   ab][ ab  ][ab][ab][ab]
// expect-output: [ab...][***ab][-ab--][   ][]
// expect-output: [да  ][  да][€€ ][🙂 ]
// expect-output: -005 +005 005 -00ff 01.50 12345 - 0-
use mono.fmt

[i32]main()
|   echo("[" + fmt.left("ab", 5) + "][" + fmt.right("ab", 5) + "][" + fmt.center("ab", 5) + "][" + fmt.left("ab", 2) + "][" + fmt.right("ab", 1) + "][" + fmt.center("ab", -2147483647 - 1) + "]")
|   echo("[" + fmt.left("ab", 5, '.') + "][" + fmt.right("ab", 5, '*') + "][" + fmt.center("ab", 5, '-') + "][" + fmt.center("", 3) + "][" + fmt.left("", 0) + "]")
|   // Ширина в символах, а не в байтах
|   echo("[" + fmt.left("да", 4) + "][" + fmt.right("да", 4) + "][" + fmt.center("€€", 3) + "][" + fmt.left("🙂", 2) + "]")
|   echo(fmt.zeros("-5", 4) + " " + fmt.zeros("+5", 4) + " " + fmt.zeros("5", 3) + " " + fmt.zeros(fmt.int(-255, 16), 5) + " " + fmt.zeros(fmt.fixed(1.5, 2), 5) + " " + fmt.zeros("12345", 2) + " " + fmt.zeros("-", 1) + " " + fmt.right("-", 2, '0'))
|   return 0
