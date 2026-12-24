// Модуль: деньги в копейках, чтобы не терять их на дробях
use
|> mono.tests
|> mono.core.parse
|> mono.core.strings

[struct]Money
|   i64 cents = 0

[Money]money(i64: cents)
|   Money m = Money()
|   m.cents = cents
|   return m

// @private: снаружи модуля эту функцию не видно
[string]twoDigits(i64: n) @private
|   if n < 10: return "0" + n
|   return "" + n

[string]show(Money: m)
|   return "" + m.cents / 100 + "." + twoDigits(m.cents % 100)

// Перегрузка: то же имя, другие аргументы
[string]show(Money: m, string: currency)
|   return show(m) + " " + currency

[result<Money>]parseMoney(string: text)
|   array<string> parts = strings.split(text, ".")
|   if len(parts) != 2 or len(parts[1]) != 2: return err(1, "expected 12.34, got " + text)
|   i32 whole = parse.int32(parts[0])?
|   i32 cents = parse.int32(parts[1])?
|   if whole < 0 or cents < 0: return err(2, "negative money: " + text)
|   return ok(money(whole->i64 * 100 + cents))

// Делит так, чтобы копейки не пропали: лишние достаются первым
[array<Money>]share(Money: total, i32: people)
|   requires people > 0
|   ensures len(result) == people
|   array<Money> parts = []
|   for i in range(people)
|   |   i64 extra = 0
|   |   if i < total.cents % people: extra = 1
|   |   push(parts, money(total.cents / people + extra))
|   return parts

// ---- Тесты. Запуск: ms test money.ms ----

[void]show_keeps_zeros() @test
|   assert_eq(show(money(1205)), "12.05")   // тест видит и @private функции
|   assert_eq(twoDigits(7), "07")

[result<void>]parse_round_trip() @test
|   array<string> texts = ["0.00", "12.34", "100.05"]
|   for text in texts
|   |   Money m = parseMoney(text)?
|   |   assert_eq(show(m), text)
|   return ok()

[void]bad_text_is_an_error() @test
|   array<string> texts = ["", "12", "12.3", "x.10", "-1.00"]
|   for text in texts
|   |   assert_err(parseMoney(text))

[void]share_loses_nothing() @test
|   i64 sum = 0
|   for part in share(money(1000), 3)
|   |   sum += part.cents
|   assert_eq(sum, 1000)

[void]share_between_nobody_panics() @test
|   assert_panics([void]() -> check_share(0))

[void]check_share(i32: people) @private
|   if people > 0 
|   |   _ ^= share(money(1), people)
|   else
|   |   panic("cannot share with zero or negative people")
