// expect-output: request 1 on the wire: be ef 01 00 00 00 01 00 0c 68 65 6c 6c 6f 2c 20 62 79 74 65 73
// expect-output: dropped: bad magic: 57005
// expect-output: dropped: length field says 6, got 4
// expect-output: dropped: short packet: 3 bytes
// expect-output: dropped: unknown kind 9
// expect-output: dropped: sum payload is not a multiple of 4
// expect-output: replies: 3
// expect-output: seq 1001 kind 129: "HELLO, BYTES"
// expect-output: seq 1002 kind 130: sum = 4500000007
// expect-output: seq 1003 kind 129: ""
// expect-output: reply 1 on the wire: be ef 81 00 00 03 e9 00 0c 48 45 4c 4c 4f 2c 20 42 59 54 45 53
// Проверка bytes без сети: клиент собирает пакеты, "сервер" разбирает, меняет и шлёт ответы.
// Формат пакета, всё в сетевом порядке (big-endian):
//   u16 magic = 0xBEEF | u8 kind | u32 seq | u16 length | payload[length]
use
|> mono.core.bytes

const i32 MAGIC = 48879      // 0xBEEF
const i32 HEADER = 9         // 2 + 1 + 4 + 2
const i32 KIND_ECHO = 1      // ответить тем же текстом заглавными буквами
const i32 KIND_SUM = 2       // payload это u32-числа, ответить их суммой
const i32 KIND_REPLY = 128   // бит ответа: kind ответа = kind запроса bor 128

[struct]Packet
|   i32 kind = 0
|   u32 seq = 0->u32
|   bytes payload = bytes()

[bytes]text(string: s)
|   bytes b = bytes()
|   b.fromString(s)
|   return b

[string]hex(bytes: b)
|   string digits = "0123456789abcdef"
|   string out = ""
|   for i in range(b.length())
|   |   i32 v = b.get(i).value->i32
|   |   if i > 0: out = out + " "
|   |   out = out + substr(digits, v / 16, 1) + substr(digits, v % 16, 1)
|   return out

// Сборка: длину пишем заглушкой и вписываем через writeU16BE, когда payload уже на месте
[bytes]encode(Packet: p)
|   bytes out = bytes()
|   out.appendU16BE(MAGIC->u16)
|   out.append(p.kind->u8)
|   out.appendU32BE(p.seq)
|   i32 lengthAt = out.length()
|   out.appendU16BE(0->u16)
|   out.append(p.payload)
|   _ ^= out.writeU16BE(lengthAt, (out.length() - HEADER)->u16)
|   return out

[result<Packet>]decode(bytes: raw)
|   if raw.length() < HEADER
|   |   return err(1, "short packet: " + cstr(raw.length()) + " bytes")
|   u16 magic = raw.readU16BE(0)?
|   if magic->i32 != MAGIC
|   |   return err(2, "bad magic: " + cstr(magic->i32))
|   Packet p = Packet()
|   p.kind = raw.get(2)?->i32
|   p.seq = raw.readU32BE(3)?
|   i32 length = raw.readU16BE(7)?->i32
|   if HEADER + length != raw.length()
|   |   return err(3, "length field says " + cstr(length) + ", got " + cstr(raw.length() - HEADER))
|   p.payload = raw.slice(HEADER, raw.length())?
|   return ok(p)

[bytes]upper(bytes: b)
|   bytes out = bytes()
|   out.copy(b)
|   for i in range(out.length())
|   |   i32 c = out.get(i).value->i32
|   |   if c >= 97 and c <= 122
|   |   |   _ ^= out.set(i, (c - 32)->u8)
|   return out

// Сервер: один запрос → один ответ с тем же seq + 1000
[result<bytes>]handle(bytes: raw)
|   Packet req = decode(raw)?
|   Packet resp = Packet()
|   resp.kind = req.kind bor KIND_REPLY
|   resp.seq = req.seq + 1000->u32
|   if req.kind == KIND_ECHO
|   |   resp.payload = upper(req.payload)
|   else if req.kind == KIND_SUM
|   |   if req.payload.length() % 4 != 0
|   |   |   return err(4, "sum payload is not a multiple of 4")
|   |   u64 total = 0->u64
|   |   for i in range(req.payload.length() / 4)
|   |   |   total = total + req.payload.readU32BE(i * 4)?->u64
|   |   resp.payload.appendU64BE(total)
|   else
|   |   return err(5, "unknown kind " + cstr(req.kind))
|   return ok(encode(resp))

[Packet]packet(i32: kind, i32: seq, bytes: payload)
|   Packet p = Packet()
|   p.kind = kind
|   p.seq = seq->u32
|   p.payload = payload
|   return p

[i32]main()
|   // Клиент собирает "входящую очередь"
|   array<bytes> inbox = []
|   push(inbox, encode(packet(KIND_ECHO, 1, text("hello, bytes"))))
|   bytes numbers = bytes()
|   numbers.appendU32BE(4000000000->u32)
|   numbers.appendU32BE(500000000->u32)
|   numbers.appendU32BE(7->u32)
|   push(inbox, encode(packet(KIND_SUM, 2, numbers)))
|   push(inbox, encode(packet(KIND_ECHO, 3, bytes())))
|
|   // Испорченные пакеты
|   bytes badMagic = encode(packet(KIND_ECHO, 4, text("x")))
|   _ ^= badMagic.writeU16BE(0, 57005->u16)   // 0xDEAD
|   push(inbox, badMagic)
|   bytes truncated = encode(packet(KIND_ECHO, 5, text("cut me")))
|   _ ^= truncated.resize(truncated.length() - 2)
|   push(inbox, truncated)
|   push(inbox, text("hey"))
|   push(inbox, encode(packet(9, 6, bytes())))
|   bytes oddSum = bytes()
|   oddSum.append(1->u8)
|   push(inbox, encode(packet(KIND_SUM, 7, oddSum)))
|
|   echo("request 1 on the wire: " + hex(inbox[0]))
|
|   // Сервер обрабатывает очередь и складывает ответы
|   array<bytes> outbox = []
|   for raw in inbox
|   |   attempt
|   |   |   push(outbox, handle(raw)?)
|   |   else error
|   |   |   echo("dropped: " + error.error)
|
|   // Клиент разбирает ответы
|   echo("replies: " + cstr(len(outbox)))
|   for raw in outbox
|   |   Packet p = decode(raw)? else: echo("broken reply"); return 1
|   |   string line = "seq " + cstr(p.seq->i64) + " kind " + cstr(p.kind) + ": "
|   |   if p.kind == (KIND_ECHO bor KIND_REPLY)
|   |   |   line = line + "\"" + (p.payload.toString() ? else "<binary>") + "\""
|   |   else
|   |   |   u64 total = p.payload.readU64BE(0)? else 0->u64
|   |   |   line = line + "sum = " + cstr(total->i64)
|   |   echo(line)
|
|   echo("reply 1 on the wire: " + hex(outbox[0]))
|   return 0
