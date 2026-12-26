// expect-output: floats ok
use mono.core.parse, mono.tests

[void]rejected<T>(result<T>: r, i32: code, string: text)
|   if r.ok: fail("accepted " + text)
|   assert(r.code == code, text + ": code " + r.code + ", " + r.error)

[void]same(string: text, string: want)
|   assert_eq(cstr(parse.float64(text).value), want)

[void]same32(string: text, string: want)
|   assert_eq(cstr(parse.float32(text).value), want)

[void]roundtrip(f64: x)
|   f64 back = parse.float64(cstr(x)).value
|   assert(back == x and 1.0 / back == 1.0 / x, cstr(x))
|   float y = x->float
|   float back32 = parse.float32(cstr(y)).value
|   assert(back32 == y and 1.0 / back32 == 1.0 / y, cstr(y))

[i32]main()
|   array<string> list15 = ["", "+", "-", ".", "+.", "e5", ".e5", "1e", "1e+", "1e5.0", "1.2.3", "--1", " 1", "1 ", "1 e5", "0x10", "0x1p3", "1_0", "1,5", "1f", "in", "infi", "inf0", "infinit", "nan(1)", "nan1", " nan", "- inf", "true"]
|   for text in list15
|   |   rejected(parse.float64(text), 1, text)
|   |   rejected(parse.float32(text), 1, text)
|   array<f64> list16 = [0.0, -0.0, 0.1, -0.1, 1.0 / 3.0, 123456789.125, 1000000000000000.0, 1.0 / 7000000000000.0]
|   for x in list16
|   |   roundtrip(x)
|   |   roundtrip(x * 10000000000000000.0)
|   same("5", "5.0")
|   same("+5.", "5.0")
|   same(".5", "0.5")
|   same("-0", "-0.0")
|   same("1E3", "1000.0")
|   same("1e-0002", "0.01")
|   // Слова в любом регистре, у nan знак не сохраняется
|   array<string> list17 = ["inf", "+INF", "Infinity", "infinity"]
|   for text in list17
|   |   same(text, "inf")
|   |   same("-inf", "-inf")
|   |   same32(text, "inf")
|   array<string> list18 = ["nan", "NaN", "-nan", "+NAN"]
|   for text in list18
|   |   same(text, "nan")
|   |   same32(text, "nan")
|   // Границы f64: максимум, наименьшее число, половина от него уже ноль со знаком
|   same("1.7976931348623157e308", "1.7976931348623157e+308")
|   same("179769313486231570814527423731704356798070567525844996598917476803157260780028538760589558632766878171540458953514382464234321326889464182768467546703537516986049910576551282076245490090389328944075868508455133942304583236903222948165808559332123348274797826204144723168738177180919299881250404026184124858368", "1.7976931348623157e+308")
|   same("179769313486231580793728971405303415079934132710037826936173778980444968292764750946649017977587207096330286416692887910946555547851940402630657488671505820681908902000708383676273854845817711531764475730270069855571366959622842914819860834936475292719074168444365510704342711559699508093042880177904174497791", "1.7976931348623157e+308")
|   rejected(parse.float64("179769313486231580793728971405303415079934132710037826936173778980444968292764750946649017977587207096330286416692887910946555547851940402630657488671505820681908902000708383676273854845817711531764475730270069855571366959622842914819860834936475292719074168444365510704342711559699508093042880177904174497792"), 2, "f64 overflow")
|   rejected(parse.float64("-1e309"), 2, "-1e309")
|   rejected(parse.float64("1e99999999999999999999"), 2, "huge exponent")
|   same("5e-324", "4.94065645841247e-324")
|   same("-1e-400", "-0.0")
|   same("0e99999999999999999999", "0.0")
|   // Границы float
|   same32("340282346638528859811704183484516925440", "3.4028235e+38")
|   same32("340282356779733661637539395458142568447", "3.4028235e+38")
|   rejected(parse.float32("340282356779733661637539395458142568448"), 2, "float overflow")
|   rejected(parse.float32("-3.5e38"), 2, "-3.5e38")
|   same32("1e-45", "1.4013e-45")
|   same32("-1e-46", "-0.0")
|   // Через f64 это число округлилось бы дважды и дало бы 1.0
|   assert(parse.float32("1.00000005960464477539062500001").value > 1.0->float, "double rounding")
|   assert_eq(parse.float32("1e39").error, "number is outside float range")
|   echo("floats ok")
|   return 0
