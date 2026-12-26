// Считает простые числа в четырёх потоках
use
|> mono.core.arrays

const i32 WORKERS = 4
const i32 LIMIT = 200000
const i32 STEP = 10000

[i1]isPrime(i32: n) @pure
|   if n < 2: return false
|   i32 d = 2
|   while d <= n / d               // d * d у больших n не влезло бы в i32
|   |   if n % d == 0: return false
|   |   d += 1
|   return true

// Берёт из канала jobs начало отрезка, считает и кладёт ответ в done
[i32]worker(chan<i32>: jobs, chan<i32>: done)
|   i32 handled = 0
|   for start in jobs              // кончится, когда канал закроют и он опустеет
|   |   i32 found = 0
|   |   for n in range(start, start + STEP)
|   |   |   if isPrime(n): found += 1
|   |   send(done, found)
|   |   handled += 1
|   return handled

[i32]main()
|   chan<i32> jobs = chan(4)       // очередь на 4 места: пятый send подождёт
|   chan<i32> done = chan(LIMIT / STEP)

|   array<task<i32>> crew = []
|   for i in range(WORKERS)
|   |   push(crew, spawn([i32]() -> worker(jobs, done)))

|   for start in range(0, LIMIT / STEP)
|   |   send(jobs, start * STEP)
|   close(jobs)                    // работы больше не будет

|   i32 total = 0
|   for i in range(LIMIT / STEP)
|   |   total += recv(done)
|   echo("primes below " + LIMIT + ": " + total)

|   i32 handled = 0
|   for t in crew
|   |   handled += wait(t)? else 0
|   echo("jobs done: " + handled)

|   // Упавшая задача не роняет программу: паника приходит как обычная ошибка
|   array<i32> empty = []
|   broken ^= spawn([i32]() -> empty[0])
|   result<i32> r = wait(broken)
|   echo("broken task: " + r.error)

|   // Задача получает копию массива, поэтому гонок за данные не бывает
|   array<i32> mine = [1, 2, 3]
|   changed ^= spawn([i32]():
|   |   push(mine, 99)
|   |   return len(mine)
|   )
|   echo("task sees " + (wait(changed)? else 0) + " items, main still has " + len(mine))
|   return 0
