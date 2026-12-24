// Правильный обход списка из getaddrinfo. check.py ломает его по одной строчке и ждёт, что это заметят
[struct]NetPeer @repr(C)
|   u16 family
|   u16 port
|   u32 ip
|   u8 padding[8]

[struct]Info @repr(C)
|   i32 flags
|   i32 family
|   i32 kind
|   i32 protocol
|   u32 length
|   ptr<NetPeer> address
|   ptr<void> canonical
|   ptr<Info> next

[extern]c("c")
|   [i32]getaddrinfo(cstr: host, cstr: service, ptr<Info>: hints, ptr<ptr<Info>>: output)
|   [void]freeaddrinfo(ptr<Info>: first)

[struct]Keeper
|   ptr<Info> p = null

[void]drop(ptr<Info>: p)
|   unsafe
|   |   c.freeaddrinfo(p)

[ptr<Info>]same(ptr<Info>: p)
|   return p

[void]walk(string: host)
|   Info hints = Info()
|   hints.family = 2
|   unsafe
|   |   ptr<Info> first = null
|   |   i32 code = c.getaddrinfo(host, "80", addr(hints), addr(first))
|   |   if code != 0: return
|   |   ptr<Info> current = first
|   |   while !ptrNull(current)
|   |   |   Info entry = load(current)
|   |   |   if !ptrNull(entry.address) and entry.length >= 16
|   |   |   |   NetPeer peer = load(entry.address)
|   |   |   current = entry.next
|   |   c.freeaddrinfo(first)

[i32]main()
|   walk("127.0.0.1")
|   return 0
