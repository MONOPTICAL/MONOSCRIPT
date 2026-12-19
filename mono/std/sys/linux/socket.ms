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
|   u32 length
|   ptr<NetAddress> address
|   ptr<void> canonical
|   ptr<NetAddrInfo> next

[extern]netos("c")
|   [ptr<i32>]__errno_location()
|   [i32]close(i32: fd) 
|   [i32]getaddrinfo(cstr: host, cstr: service, ptr<NetAddrInfo>: hints, ptr<ptr<NetAddrInfo>>: output)
|   [void]freeaddrinfo(ptr<NetAddrInfo>: first)
|   [i32]socket(i32: family, i32: kind, i32: protocol)
|   [i32]connect(i32: fd, ptr<NetAddress>: address, u32: size)
|   [i32]bind(i32: fd, ptr<NetAddress>: address, u32: size)
|   [i32]listen(i32: fd, i32: backlog)
|   [i32]accept(i32: fd, ptr<NetAddress>: peer, ptr<u32>: size)
|   [i32]getsockname(i32: fd, ptr<NetAddress>: address, ptr<u32>: size)
|   [u16]ntohs(u16: port)
|   [u32]ntohl(u32: ip)
|   [i32]setsockopt(i32: fd, i32: level, i32: name, ptr<void>: value, u32: size)
|   [i32]shutdown(i32: fd, i32: how)
|   [isize]send(i32: fd, ptr<u8>: buffer, usize: length, i32: flags)
|   [isize]recv(i32: fd, ptr<u8>: buffer, usize: length, i32: flags)
|   [isize]sendto(i32: fd, ptr<u8>: buffer, usize: length, i32: flags, ptr<NetAddress>: peer, u32: size)
|   [isize]recvfrom(i32: fd, ptr<u8>: buffer, usize: length, i32: flags, ptr<NetAddress>: peer, ptr<u32>: size)

/*
__errno_location() returns a pointer to the thread-local errno variable.
close closes the file descriptor specified by fd. Returns 0 on success, or -1 on error and sets errno.
getaddrinfo performs DNS resolution for the given host and service, filling the output with address information. Returns 0 on success or a non-zero error code.
freeaddrinfo frees the memory allocated by getaddrinfo.
socket creates a new socket with the specified family, kind, and protocol. Returns the file descriptor or -1 on error.
connect connects the socket specified by fd to the given address. Returns 0 on success or -1 on error.
bind binds the socket specified by fd to the given address. Returns 0 on success or -1 on error.
listen marks the socket specified by fd as a passive socket to accept incoming connections. Returns 0 on success or -1 on error.
accept accepts an incoming connection on the socket specified by fd. Returns the new socket file descriptor or -1 on error.
getsockname retrieves the local address of the socket specified by fd. Returns 0 on success or -1 on error.
ntohs converts a 16-bit number from network byte order to host byte order.
ntohl converts a 32-bit number from network byte order to host byte order.
setsockopt sets a socket option such as SO_REUSEADDR or SO_RCVTIMEO. Returns 0 on success or -1 on error.
shutdown stops sending (1), receiving (0) or both (2) on a connected socket. Returns 0 on success or -1 on error.
send sends data on the socket specified by fd. Returns the number of bytes sent or -1 on error.
recv receives data from the socket specified by fd. Returns the number of bytes received or -1 on error.
sendto sends data to a specific address using the socket specified by fd. Returns the number of bytes sent or -1 on error.
recvfrom receives data from a specific address using the socket specified by fd. Returns the number of bytes received or -1 on error.
*/

// struct timeval for SO_RCVTIMEO and SO_SNDTIMEO
[struct]NetTimeval @repr(C)
|   i64 seconds
|   i64 microseconds
