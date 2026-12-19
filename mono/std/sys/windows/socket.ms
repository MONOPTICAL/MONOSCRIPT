// IPv4 socket ABI. The address bytes and port stay in network order.
[struct]NetAddress @repr(C)
|   u16 family
|   u16 port
|   u32 ip
|   u8 padding[8]

[struct]NetAddrInfo @repr(C)
|   i32 flags
|   i32 family
|   i32 kind
|   i32 protocol
|   usize length
|   ptr<void> canonical
|   ptr<NetAddress> address
|   ptr<NetAddrInfo> next

[extern]netos("ws2_32")
|   [i32]WSAStartup(u16: version, ptr<void>: info)
|   [i32]WSACleanup()
|   [i32]WSAGetLastError()
|   [i32]closesocket(isize: fd)
|   [i32]getaddrinfo(cstr: host, cstr: service, ptr<NetAddrInfo>: hints, ptr<ptr<NetAddrInfo>>: output)
|   [void]freeaddrinfo(ptr<NetAddrInfo>: first)
|   [isize]socket(i32: family, i32: kind, i32: protocol)
|   [i32]connect(isize: fd, ptr<NetAddress>: address, i32: size)
|   [i32]bind(isize: fd, ptr<NetAddress>: address, i32: size)
|   [i32]listen(isize: fd, i32: backlog)
|   [isize]accept(isize: fd, ptr<NetAddress>: peer, ptr<i32>: size)
|   [i32]getsockname(isize: fd, ptr<NetAddress>: address, ptr<i32>: size)
|   [u16]ntohs(u16: port)
|   [u32]ntohl(u32: ip)
|   [i32]setsockopt(isize: fd, i32: level, i32: name, ptr<void>: value, i32: size)
|   [i32]shutdown(isize: fd, i32: how)
|   [i32]send(isize: fd, ptr<u8>: buffer, i32: length, i32: flags)
|   [i32]recv(isize: fd, ptr<u8>: buffer, i32: length, i32: flags)
|   [i32]sendto(isize: fd, ptr<u8>: buffer, i32: length, i32: flags, ptr<NetAddress>: peer, i32: size)
|   [i32]recvfrom(isize: fd, ptr<u8>: buffer, i32: length, i32: flags, ptr<NetAddress>: peer, ptr<i32>: size)
