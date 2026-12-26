use
|> mono.net.http
|> mono.core.os

[i32]status(string: url)
|   http.Response reply = http.get(url)? else: return 0
|   return reply.status

[void]forever(string: url)
|   while true
|   |   _ ^= http.get(url)

// "wait": the first requests of the process start together and all succeed.
// "exit": main returns while other tasks are inside their first TLS handshakes.
[i32]main()
|   array<string> args = os.args()
|   if len(args) != 2: return 2
|   string url = args[1]
|   if args[0] == "wait"
|   |   array<task<i32>> tasks = []
|   |   for i in range(4)
|   |   |   push(tasks, spawn([i32]() -> status(url)))
|   |   for t in tasks
|   |   |   i32 code = wait(t)? else -1
|   |   |   if code != 200: return 1
|   |   return 0
|   for i in range(6)
|   |   _ ^= spawn([void]() -> forever(url))
|   string delay = ""
|   for i in range(3000)
|   |   delay += "x"
|   return 0
