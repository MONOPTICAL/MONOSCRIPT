// expect-output: 4000 0 4000
// expect-output: same 1 1 1 1
// Хеш читает строку по 8 байт: длины вокруг 8 и 16, общий хвост и общее начало не должны путаться
[string]long(i32: n, string: c)
|   string s = ""
|   for i in range(n)
|   |   s = s + c
|   return s

[i32]main()
|   map<string, i32> m = {}
|   for n in range(40)
|   |   for k in range(50)
|   |   |   m[long(n, "a") + "|" + k] = n * 100 + k
|   |   |   m["" + k + "|" + long(n, "a") + "z"] = 10000 + n * 100 + k
|   i32 wrong = 0
|   for n in range(40)
|   |   for k in range(50)
|   |   |   if m[long(n, "a") + "|" + k] != n * 100 + k: wrong += 1
|   |   |   if m["" + k + "|" + long(n, "a") + "z"] != 10000 + n * 100 + k: wrong += 1
|   i32 order = 0
|   for key in m
|   |   order += 1
|   echo(cstr(len(m)) + " " + wrong + " " + order)

|   // Одинаковое содержимое в разных объектах: литерал, склейка, кусок другой строки
|   map<string, i32> s = {}
|   s["12345678"] = 1
|   s[""] = 1
|   s["1234567890abcdefg"] = 1
|   echo("same " + s["1234" + "5678"] + " " + s[substr("x12345678y", 1, 8)] + " " + s[long(0, "a")] + " " + s["1234567890" + "abcdefg"])
|   return 0
