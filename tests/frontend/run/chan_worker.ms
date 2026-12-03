// expect-output: 200
// Воркер читает канал через for, пока его не закроют, и отвечает через второй канал
[void]worker(chan<string>: jobs, chan<i32>: done)
|   i32 n = 0
|   for job in jobs
|   |   n = n + len(job)
|   send(done, n)

[i32]main()
|   chan<string> jobs = chan(4)
|   chan<i32> done = chan(1)
|   w ^= spawn([void]() -> worker(jobs, done))
|   for i in range(100)
|   |   send(jobs, "ab")
|   close(jobs)
|   echo(cstr(recv(done)))
|   _ ^= wait(w)
|   return 0
