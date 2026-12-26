// expect-output: ok
// Одно зерно даёт одни и те же числа на всех системах: эталон посчитан отдельной программой на Python
use
|> mono.tests
|> mono.core.arrays
|> mono.random
|> mono.encoding

[void]panics(func: f() -> i32)
|   i1 caught = false
|   attempt
|   |   _ ^= f()
|   panic info
|   |   caught = true
|   assert(caught)

[array<i32>]sequence()
|   array<i32> a = []
|   for i in range(100)
|   |   push(a, i)
|   return a

[string]text(array<i32>: a)
|   string t = ""
|   for x in a
|   |   t += x + " "
|   return t

[i32]main()
|   random.Generator g = random.Generator(42)
|   assert_eq("" + g.next(), "13679457532755275413")
|   assert_eq("" + g.next(), "2949826092126892291")
|   assert_eq("" + g.next(), "5139283748462763858")
|
|   array<i32> hits = make<i32>(7)
|   for i in range(70000)
|   |   i32 place = g.int(-3, 4) + 3
|   |   hits[place] += 1
|   for h in hits
|   |   assert(h > 9500 and h < 10500)
|   for i in range(1000)
|   |   f64 x = g.fraction()
|   |   assert(x >= 0.0 and x < 1.0)
|   |   assert_eq(g.chance(0.0), false)
|   |   assert_eq(g.chance(1.0), true)
|   |   assert_eq(g.long(5, 6), 5)
|
|   array<i32> a = sequence()
|   array<i32> b = sequence()
|   random.shuffle(a, random.Generator(1))
|   random.shuffle(b, random.Generator(1))
|   assert_eq(text(a), text(b))
|   arrays.sort(b)
|   assert(text(a) != text(b))
|   assert_eq(text(b), text(sequence()))
|   array<i32> some = random.sample(b, 10, g)
|   arrays.sort(some)
|   assert_eq(len(some), 10)
|   for i in range(1, 10)
|   |   assert(some[i] > some[i - 1])
|   assert(arrays.contains(b, random.pick(b, g)))
|   panics([i32]() -> random.Generator(1).int(3, 3))
|   panics([i32]() -> len(random.sample([1, 2], 3, random.Generator(1))))
|
|   array<u8> key = random.secureBytes(32)? else: return 1
|   array<u8> other = random.secureBytes(32)? else: return 1
|   assert_eq(len(key), 32)
|   assert(encoding.toHex(key) != encoding.toHex(other))
|   assert_eq(random.secureBytes(-1).ok, false)
|   assert_eq(random.fresh().ok, true)
|   echo("ok")
|   return 0
