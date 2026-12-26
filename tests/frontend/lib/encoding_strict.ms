// expect-output: ok
// Строгое чтение hex и Base64: у каждого значения одна запись. И числа в bytes с порядком байтов
use
|> mono.tests
|> mono.encoding
|> mono.text.utf8
|> mono.core.bytes

[string]plain(string: text)
|   array<u8> data = encoding.fromBase64(text)? else: return "error"
|   return utf8.fromBytes(data)? else "error"

[result<void>]numbers()
|   bytes b = bytes(0)
|   b.appendI16BE(-2)
|   b.appendI16LE(-2)
|   b.appendI32BE(-3)
|   b.appendI32LE(-3)
|   b.appendI64BE(-4)
|   b.appendI64LE(-4)
|   b.appendF32BE(1.5)
|   b.appendF32LE(1.5)
|   b.appendF64BE(-0.1)
|   b.appendF64LE(-0.1)
|   assert_eq(encoding.toHex(b.data), "fffefefffffffffdfdfffffffffffffffffffffcfcffffffffffffff3fc000000000c03fbfb999999999999a9a9999999999b9bf")
|   assert_eq(b.readI16BE(0)?, -2)
|   assert_eq(b.readI16LE(2)?, -2)
|   assert_eq(b.readI32BE(4)?, -3)
|   assert_eq(b.readI32LE(8)?, -3)
|   assert_eq(b.readI64BE(12)?, -4)
|   assert_eq(b.readI64LE(20)?, -4)
|   assert_eq(b.readF64BE(36)?, -0.1)
|   assert_eq(b.readF64LE(44)?, -0.1)
|   assert_eq(b.readF64LE(45).ok, false)
|   return ok()

[result<void>]run()
|   array<string> texts = ["", "f", "fo", "foo", "foob", "fooba", "foobar"]
|   array<string> coded = ["", "Zg==", "Zm8=", "Zm9v", "Zm9vYg==", "Zm9vYmE=", "Zm9vYmFy"]
|   for i in range(len(texts))
|   |   assert_eq(encoding.toBase64(utf8.toBytes(texts[i])), coded[i])
|   |   assert_eq(plain(coded[i]), texts[i])
|   // Не та длина, лишние биты, чужие знаки, "=" не на месте
|   array<string> wrong = ["Zg", "Zg=", "Zh==", "Zm9=", "Zm 8=", "Zm8=Zm8=", "====", "Zm9-", "Zm8=\n"]
|   for text in wrong
|   |   assert_eq(plain(text), "error")
|   array<u8> high = [251, 255]
|   assert_eq(encoding.toBase64(high), "+/8=")
|   assert_eq(encoding.toBase64Url(high), "-_8")
|   assert_eq(len(encoding.fromBase64Url("-_8")?), 2)
|   assert_eq(encoding.fromBase64Url("-_8=").ok, false)
|   assert_eq(encoding.toHex(encoding.fromBase64Loose(" -/\n8 ")?), "fbff")
|   assert_eq(encoding.toHex(encoding.fromHex("00fF10")?), "00ff10")
|   assert_eq(encoding.fromHex("0").ok, false)
|   assert_eq(encoding.fromHex("0g").error, "hex: wrong character at byte 1")
|   numbers()?
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   echo("ok")
|   return 0
