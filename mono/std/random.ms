// Two different things: Generator repeats the same numbers for the same seed, on every system and in every version,
// and is for tests, games and simulations. secureBytes asks the system and is for keys, tokens and passwords
[namespace]random
|   // SplitMix64 (Steele, Lea, Flood, 2014). Whoever sees one number can compute all the next ones: never use it for secrets.
|   // spawn gives the other task a copy, which repeats the same numbers. Give each task its own seed
|   [struct]Generator
|   |   u64 state = 0 @private
|   |
|   |   // The same seed always gives the same numbers
|   |   [void]init(i64: seed)
|   |   |   self.state = seed->u64
|   |
|   |   // Any of the 2^64 values
|   |   [u64]next()
|   |   |   self.state = self.state + (bnot 7046029254386353130->u64)
|   |   |   u64 z = self.state
|   |   |   z = (z xor (z shr 30)) * (bnot 4658895280553007686->u64)
|   |   |   z = (z xor (z shr 27)) * (bnot 7723592293110705684->u64)
|   |   |   return z xor (z shr 31)
|   |
|   |   // From lo up to but not including hi, as in range(lo, hi). All values are equally likely
|   |   [i32]int(i32: lo, i32: hi)
|   |   |   if lo >= hi: panic("random: empty range")
|   |   |   return (lo->i64 + self.below(hi->i64 - lo->i64))->i32
|   |
|   |   // The same for i64. hi - lo has to fit into i64
|   |   [i64]long(i64: lo, i64: hi)
|   |   |   if lo >= hi: panic("random: empty range")
|   |   |   if lo < 0 and hi > 9223372036854775807 + lo: panic("random: range is too wide")
|   |   |   return lo + self.below(hi - lo)
|   |
|   |   [i64]below(i64: size) @private
|   |   |   u64 n = size->u64
|   |   |   if size <= 0: return 0
|   |   |   // The remainder of all 2^64 values would make small numbers a little more frequent, so skip that tail
|   |   |   u64 tail = (bnot 0->u64) % n + 1->u64
|   |   |   u64 last = bnot 0->u64
|   |   |   if tail != n: last = last - tail
|   |   |   while true
|   |   |   |   u64 x = self.next()
|   |   |   |   if x <= last
|   |   |   |   |   u64 rest = x % n
|   |   |   |   |   return rest->i64
|   |   |   return 0
|   |
|   |   // From 0.0 up to but not including 1.0, all 53 bits of f64
|   |   [f64]fraction()
|   |   |   u64 bits = self.next() shr 11
|   |   |   return bits->f64 / 9007199254740992.0
|   |
|   |   // true with this probability from 0.0 to 1.0
|   |   [i1]chance(f64: probability)
|   |   |   return self.fraction() < probability
|
|   // Generator with a seed from the system: different numbers on each run, still not for secrets
|   [result<Generator>]fresh()
|   |   array<u8> bytes = ms_random_bytes(8)?
|   |   i64 seed = ms_bytes_read_uint(bytes, 0, 8, false)->i64
|   |   return ok(Generator(seed))
|
|   // Random bytes of the operating system, for secrets
|   [result<array<u8>>]secureBytes(i32: count)
|   |   return ms_random_bytes(count)
|
|   // Puts the elements in a random order in place, every order is equally likely. O(n)
|   [void]shuffle<T>(array<T>: items, Generator: g)
|   |   for k in range(1, len(items))
|   |   |   i32 i = len(items) - k
|   |   |   i32 j = g.int(0, i + 1)
|   |   |   T moved = items[i]
|   |   |   items[i] = items[j]
|   |   |   items[j] = moved
|
|   // One of the elements. Panics if there are none
|   [T]pick<T>(array<T>: items, Generator: g)
|   |   if len(items) == 0: panic("random: nothing to pick from")
|   |   return items[g.int(0, len(items))]
|
|   // count different places of the array in random order, a new array. Panics if there are fewer
|   [array<T>]sample<T>(array<T>: items, i32: count, Generator: g)
|   |   if count < 0 or count > len(items): panic("random: sample is larger than the array")
|   |   array<T> rest = copy(items)
|   |   for i in range(count)
|   |   |   i32 j = g.int(i, len(rest))
|   |   |   T moved = rest[i]
|   |   |   rest[i] = rest[j]
|   |   |   rest[j] = moved
|   |   while len(rest) > count
|   |   |   pop(rest)
|   |   return rest
