// sockaddr_in and sockaddr_in6 in one record, told apart by family. Everything stays in network order.
[struct]NetAddress @repr(C)
|   u16 family
|   u16 port
|   u32 ip                // IPv4 address. For IPv6 this is the flow label, always 0 here
|   u32 ip6a              // IPv6 address, 16 bytes in four parts
|   u32 ip6b
|   u32 ip6c
|   u32 ip6d
|   u32 scope             // IPv6 interface number for link-local addresses, in host order

// System calls and native helpers for mono.net.socket. Programs should use mono.net.tcp and mono.net.udp.
// The compiler trusts the effects declared here, so they have to be true.
// @effects() means that the function touches only its own descriptor and nothing outside
[extern]netos("c")
|   // Cancellation, name lookup and connecting with a deadline are in mono/std/net/connect_native.d,
|   // the shared socket number is in mono/std/core/handles.d
|   [ptr<void>]ms_cancel_new() @effects()
|   [void]ms_cancel_set(ptr<void>: flag) @effects(state.mutate)
|   [i32]ms_cancel_get(ptr<void>: flag) @effects()
|   [ptr<void>]ms_lookup_new(cstr: host, i32: port, i32: kind, i32: numeric) @effects()
|   [i32]ms_lookup_run(ptr<void>: search, i64: deadline, ptr<void>: cancel) @effects(net.connect)
|   [i32]ms_lookup_next(ptr<void>: search, ptr<NetAddress>: output, u32: size) @effects()
|   [void]ms_lookup_free(ptr<void>: search) @effects()
|   [i64]ms_connect_deadline(i32: milliseconds) @effects()
|   [i32]ms_socket_blocking(i64: fd, i32: blocking) @effects()
|   [i32]ms_connect_wait(i64: fd, i64: deadline, i32: addresses, ptr<void>: cancel) @effects(net.connect)
|   [ptr<void>]ms_handle_new(i64: fd) @effects()
|   [i64]ms_handle_enter(ptr<void>: handle) @effects()
|   [i64]ms_handle_leave(ptr<void>: handle) @effects()
|   [i64]ms_handle_close(ptr<void>: handle) @effects()
|   [ptr<i32>]__errno_location() @effects()
|   [i32]close(i32: fd) @effects()
|   [i32]socket(i32: family, i32: kind, i32: protocol) @effects()
|   [i32]connect(i32: fd, ptr<NetAddress>: address, u32: size) @effects(net.connect)
|   [i32]bind(i32: fd, ptr<NetAddress>: address, u32: size) @effects(net.listen)
|   [i32]listen(i32: fd, i32: backlog) @effects(net.listen)
|   [i32]accept(i32: fd, ptr<NetAddress>: peer, ptr<u32>: size) @effects(net.listen)
|   [i32]getsockname(i32: fd, ptr<NetAddress>: address, ptr<u32>: size) @effects()
|   [u16]ntohs(u16: port) @pure
|   [u32]ntohl(u32: ip) @pure
|   [i32]setsockopt(i32: fd, i32: level, i32: name, ptr<void>: value, u32: size) @effects()
|   [i32]shutdown(i32: fd, i32: how) @effects(net.write)
|   [isize]send(i32: fd, ptr<u8>: buffer, usize: length, i32: flags) @effects(net.write)
|   [isize]recv(i32: fd, ptr<u8>: buffer, usize: length, i32: flags) @effects(net.read, state.mutate)
|   [isize]sendto(i32: fd, ptr<u8>: buffer, usize: length, i32: flags, ptr<NetAddress>: peer, u32: size) @effects(net.write)
|   [isize]recvfrom(i32: fd, ptr<u8>: buffer, usize: length, i32: flags, ptr<NetAddress>: peer, ptr<u32>: size) @effects(net.read, state.mutate)

/*
__errno_location() returns a pointer to the thread-local errno variable.
close closes the file descriptor specified by fd. Returns 0 on success, or -1 on error and sets errno.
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
