// Сокет -1: все вызовы вернут ошибку и ничего не отправят, но указатели и длины в них настоящие
[struct]NetPeer @repr(C)
|   u16 family
|   u16 port
|   u32 ip
|   u8 padding[8]

[extern]c("c")
|   [isize]recv(i32: fd, ptr<void>: buffer, usize: length, i32: flags)
|   [isize]send(i32: fd, ptr<u8>: buffer, usize: length, i32: flags)
|   [isize]sendto(i32: fd, ptr<u8>: buffer, usize: length, i32: flags, ptr<NetPeer>: peer, u32: size)
|   [isize]recvfrom(i32: fd, ptr<u8>: buffer, usize: length, i32: flags, ptr<NetPeer>: peer, ptr<u32>: size)
|   [i32]connect(i32: fd, ptr<NetPeer>: peer, u32: size)
|   [i32]accept(i32: fd, ptr<NetPeer>: peer, ptr<u32>: size)
|   [i32]setsockopt(i32: fd, i32: level, i32: name, ptr<void>: value, u32: size)
|   [i32]shutdown(i32: fd)
|   [ptr<i32>]__errno_location()

[i32]main()
|   array<u8> bytes = make<u8>(8)
|   NetPeer peer = NetPeer()
|   u32 size = 16
|   i32 enable = 1
|   unsafe
|   |   c.recv(-1, data(bytes), 8->usize, 0)
|   |   c.recv(-1, ptrAdd(data(bytes), 4), 4->usize, 0)
|   |   c.send(-1, data(bytes), len(bytes)->usize, 0)
|   |   c.sendto(-1, data(bytes), 0->usize, 0, addr(peer), 16)
|   |   c.recvfrom(-1, data(bytes), 8->usize, 0, addr(peer), addr(size))
|   |   c.connect(-1, addr(peer), 16)
|   |   c.setsockopt(-1, 1, 2, addr(enable), 4)
|   |   echo(cstr(load(c.__errno_location())))
|   return 0
