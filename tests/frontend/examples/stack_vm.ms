// expect-output: 3 dup * 4 dup * +  =>  25
// expect-output: contract caught: requires failed in take
// expect-output: #3  1 0 /  error 9: division by zero
// expect-output: #4  1 +  error 5: stack underflow at #1 (+)
// expect-output: #8  100 7 % 7 swap -  = 5 in 6 steps
// expect-output: round trip: passed = 5
// A tiny stack machine: source text -> tokens -> bytecode -> verified -> value.
// Programs run on a crew of worker tasks fed through channels; the summary is JSON.
// Touches: enums, generic structs, contracts with old(), @pure, overloading, generics,
// lambdas in maps, pipes and taps, result/?/? else, attempt/else/panic/finally,
// late fields, Option, multi-line strings, tasks + channels, JSON, bitwise ops, @test.
// Every contract, index and panic here is proven: ms --verify-strict run tests/frontend/examples/stack_vm.ms
use
|> mono.core.strings
|> mono.core.parse
|> mono.core.arrays
|> mono.core.option
|> mono.json
|> mono.tests

const i32 STACK_LIMIT = 16
const i32 WORKERS = 3

[enum]Op
|   Push
|   Add
|   Sub
|   Mul
|   Div
|   Mod
|   Pow
|   Shl
|   Dup
|   Swap
|   Neg
|   Max

// ---------- opcode metadata ----------


[array<string>]opNames() @pure
|   return ["push", "+", "-", "*", "/", "%", "pow", "shl", "dup", "swap", "neg", "max"]

[map<string, Op>]keywords() @pure
|   map<string, Op> words = {}
|   array<string> names = opNames()
|   for i in range(1, len(names))
|   |   if i >= 0 and i < len(names): words[names[i]] = i->Op
|   return words

// How many values an op reads, and how much it changes the depth.
[i32]needs(Op: op) @pure
|   ensures result >= 0 and result <= 2
|   ensures op == Op.Push or result >= 1
|   ensures op == Op.Push or op == Op.Dup or op == Op.Neg or result == 2
|   if op == Op.Push: return 0
|   if op == Op.Dup or op == Op.Neg: return 1
|   return 2

[i32]delta(Op: op) @pure
|   ensures result >= -1 and result <= 1
|   ensures (op != Op.Push and op != Op.Dup) or result == 1
|   ensures (op != Op.Swap and op != Op.Neg) or result == 0
|   if op == Op.Push or op == Op.Dup: return 1
|   if op == Op.Swap or op == Op.Neg: return 0
|   return -1

// ---------- generic helpers ----------

[A]fold<T, A>(array<T>: items, A: init, func: step(A: acc, T: x) -> A) @pure
|   A acc = init
|   for x in items
|   |   acc = step(acc, x)
|   return acc

[struct]Stack<T>
|   array<T> items = []
|
|   [void]put(T: x) @effects(state.mutate)
|   |   requires len(self.items) < STACK_LIMIT
|   |   ensures len(self.items) == old(len(self.items)) + 1
|   |   push(self.items, x)
|
|   [T]take() @effects(state.mutate)
|   |   requires len(self.items) > 0
|   |   ensures len(self.items) == old(len(self.items)) - 1
|   |   return pop(self.items)
|
|   [void]clear() @effects(state.mutate)
|   |   ensures len(self.items) == 0
|   |   resize(self.items, 0)
|
|   [i32]size() @pure
|   |   return len(self.items)

// ---------- bytecode ----------

[struct]Instr
|   Op op = Op.Push
|   i64 arg = 0

|   [void]init(Op: o, i64: a)
|   |   self.op = o
|   |   self.arg = a

[string]show(Op: op) @pure
|   array<string> names = opNames()
|   i32 i = op->i32
|   if i >= 0 and i < len(names): return names[i]
|   return "?"

[string]show(Instr: ins) @pure
|   if ins.op == Op.Push: return cstr(ins.arg)
|   return show(ins.op)

[string]show(array<Instr>: code) @pure
|   return fold(code, "", [string](string: acc, Instr: ins) -> acc + " " + show(ins)) |> strings.trim

// ---------- front end ----------

[string]stripComment(string: line) @pure
|   i32 at = strings.indexOf(line, "#")
|   if at < 0: return line
|   return strings.substr(line, 0, at)

[array<string>]tokenize(string: src) @pure
|   array<string> out = []
|   for line in strings.split(src, "\n")
|   |   code ^= line |> stripComment |> strings.trim
|   |   if len(code) == 0: continue
|   |   for tok in strings.split(code, " ")
|   |   |   if len(tok) > 0 and len(out) < 2147483647: push(out, tok)
|   return out

[string]oneLine(string: src) @pure
|   return src |> tokenize |> fold("", [string](string: acc, string: t) -> acc + " " + t) |> strings.trim

[result<array<Instr>>]compile(array<string>: tokens) @pure
|   map<string, Op> words = keywords()
|   array<Instr> code = []
|   for tok in tokens
|   |   if has(words, tok)
|   |   |   push(code, Instr(words[tok], 0))
|   |   |   continue
|   |   n ^= parse.int32(tok)? else: return err(3, "unknown word '" + tok + "': " + error.error)
|   |   push(code, Instr(Op.Push, n->i64))
|   return ok(code)

// Static check: no underflow, bounded depth, exactly one value at the end.
[result<void>]verify(array<Instr>: code) @pure
|   i32 depth = 0
|   i32 peak = 0
|   for i in range(len(code))
|   |   if i < 0 or i >= len(code): break
|   |   Op op = code[i].op
|   |   if depth < needs(op)
|   |   |   return err(5, "stack underflow at #" + i + " (" + show(op) + ")")
|   |   depth = depth + delta(op)
|   |   if depth > peak: peak = depth
|   if peak > STACK_LIMIT: return err(6, "needs depth " + peak + ", limit is " + STACK_LIMIT)
|   net ^= fold(code, 0, [i32](i32: d, Instr: ins) -> d + delta(ins.op))
|   if net != 1: return err(7, "leaves " + net + " values, expected 1")
|   return ok()

// ---------- the machine ----------

// Division, power and shift are not defined for every pair, so an op returns a result instead of panicking.
[result<i64>]divide(i64: a, i64: b) @pure
|   if b == 0: return err(9, "division by zero")
|   if b == -1: return ok(0 - a)
|   return ok(a / b)

[result<i64>]remainder(i64: a, i64: b) @pure
|   if b == 0: return err(9, "division by zero")
|   return ok(a % b)

[result<i64>]power(i64: a, i64: b) @pure
|   if b < 0: return err(10, "negative exponent " + b)
|   return ok(a ** b)

[result<i64>]shiftLeft(i64: a, i64: b) @pure
|   if b < 0 or b > 63: return err(11, "cannot shift by " + b)
|   return ok(a shl b)

[map<i32, func<i64, i64, result<i64>>>]binaryOps()
|   map<i32, func<i64, i64, result<i64>>> t = {}
|   t[Op.Add->i32] = [result<i64>](i64: a, i64: b) -> ok(a + b)
|   t[Op.Sub->i32] = [result<i64>](i64: a, i64: b) -> ok(a - b)
|   t[Op.Mul->i32] = [result<i64>](i64: a, i64: b) -> ok(a * b)
|   t[Op.Div->i32] = divide
|   t[Op.Mod->i32] = remainder
|   t[Op.Pow->i32] = power
|   t[Op.Shl->i32] = shiftLeft
|   t[Op.Max->i32] = [result<i64>](i64: a, i64: b):
|   |   if a > b: return ok(a)
|   |   return ok(b)
|   return t

[struct]Machine
|   late string name
|   Stack<i64> stack = Stack()
|   map<i32, func<i64, i64, result<i64>>> ops = binaryOps()
|   Option<i64> last = Option()
|   i32 steps = 0

|   [string]label() @pure
|   |   if defined self.name: return self.name
|   |   return "anonymous"
|
|   // verify() already rejects bad bytecode, but run() can be called without it, so it checks the depth itself.
|   [result<i64>]run(array<Instr>: code) @effects(state.mutate)
|   |   self.stack.clear()
|   |   self.steps = 0
|   |   for ins in code
|   |   |   self.steps = self.steps + 1
|   |   |   i32 depth = self.stack.size()
|   |   |   if depth < needs(ins.op) or depth > STACK_LIMIT - delta(ins.op)
|   |   |   |   return err(8, "bad stack depth " + depth + " before " + show(ins.op))
|   |   |   if ins.op == Op.Push
|   |   |   |   self.stack.put(ins.arg)
|   |   |   else if ins.op == Op.Dup
|   |   |   |   i64 top = self.stack.take()
|   |   |   |   self.stack.put(top)
|   |   |   |   self.stack.put(top)
|   |   |   else if ins.op == Op.Swap
|   |   |   |   i64 b = self.stack.take()
|   |   |   |   i64 a = self.stack.take()
|   |   |   |   self.stack.put(b)
|   |   |   |   self.stack.put(a)
|   |   |   else if ins.op == Op.Neg
|   |   |   |   self.stack.put(0 - self.stack.take())
|   |   |   else
|   |   |   |   i64 b = self.stack.take()
|   |   |   |   i64 a = self.stack.take()
|   |   |   |   if !has(self.ops, ins.op->i32): return err(12, "no handler for " + show(ins.op))
|   |   |   |   self.stack.put(self.ops[ins.op->i32](a, b)?)
|   |   if self.stack.size() == 0: return err(7, "nothing to return")
|   |   i64 value = self.stack.take()
|   |   self.last.set(value)
|   |   return ok(value)

[result<i64>]evaluate(Machine: m, string: src) @effects(state.mutate)
|   array<Instr> code = src |> tokenize |> compile? |!> verify()?
|   return m.run(code)

// ---------- concurrency ----------

[struct]Job
|   i32 id = 0
|   string source = ""

[struct]Outcome
|   i32 id = 0
|   i1 success = false
|   i64 value = 0
|   string message = ""
|   i32 steps = 0

[void]worker(i32: index, chan<Job>: jobs, chan<Outcome>: done) @effects(state.mutate, sync)
|   Machine m = Machine()
|   m.name = "worker-" + index
|   for job in jobs
|   |   Outcome o = Outcome()
|   |   o.id = job.id
|   |   m.steps = 0
|   |   attempt
|   |   |   o.value = evaluate(m, job.source)?
|   |   |   o.success = true
|   |   else e
|   |   |   o.message = "error " + e.code + ": " + e.error
|   |   panic p
|   |   |   o.message = "panic: " + p.message
|   |   finally
|   |   |   o.steps = m.steps
|   |   send(done, o)

[void]banner(string: title) @effects(io.stdout)
|   echo("== " + title + " ==")

[result<i64>]readPassed(string: text) @effects(state.mutate)
|   json.Value doc = json.parse(text)?
|   json.Value passed = doc.get("passed")?
|   return passed.asInt()

// ---------- main ----------

[i32]main() @effects(io.stdout, state.mutate, sync, thread.spawn)
|   string squares =
|   |   \\# 3*3 + 4*4, written over two lines
|   |   \\3 dup *
|   |   \\4 dup * +
|
|   banner("single machine")
|   Machine solo = Machine()
|   echo("machine: " + solo.label())
|   solo.name = "solo"
|   array<Instr> code = squares |> tokenize |> compile? else: echo(error.error); return 1
|   echo(show(code) + "  =>  " + (solo.run(code)? else -1))
|   if solo.last.hasValue(): echo(solo.label() + " remembers " + cstr(solo.last.unwrap()))
|
|   attempt
|   |   Stack<i64> empty = Stack()
|   |   empty.take()
|   panic info
|   |   echo("contract caught: " + info.message)
|
|   banner("parallel run")
|   array<string> sources = [squares, "2 3 4 * +", "2 10 pow 1 shl", "1 0 /", "1 +", "7 x9 +", "5 3 max 9 max neg", "1 2 3", "100 7 % 7 swap -"]
|   final i32 total = len(sources)
|   chan<Job> jobs = chan(total)
|   chan<Outcome> done = chan(total)
|   array<task<void>> crew = []
|   for w in range(WORKERS)
|   |   if len(crew) < 2147483647: push(crew, spawn([void]() -> worker(w, jobs, done)))
|
|   for i in range(total)
|   |   Job j = Job()
|   |   j.id = i
|   |   if i >= 0 and i < len(sources): j.source = sources[i]
|   |   send(jobs, j)
|   close(jobs)
|
|   array<Outcome> byId = make<Outcome>(total)
|   for i in range(total)
|   |   Outcome o = recv(done)
|   |   i32 id = o.id
|   |   if id >= 0 and id < len(byId): byId[id] = o
|   for t in crew
|   |   _ ^= wait(t)
|
|   for o in byId
|   |   string verdict = o.message
|   |   if o.success: verdict = "= " + o.value + " in " + o.steps + " steps"
|   |   i32 id = o.id
|   |   if id >= 0 and id < len(sources): echo("#" + id + "  " + oneLine(sources[id]) + "  " + verdict)
|
|   banner("summary")
|   array<Outcome> good = byId |> arrays.filter([i1](Outcome: o) -> o.success)
|   i64 sum = good |> arrays.mapped([i64](Outcome: o) -> o.value) |> arrays.sum
|   i64 checksum = 17
|   for o in good
|   |   checksum = (checksum * 31 + o.value) band 65535
|
|   json.Value summary = json.objectValue()
|   summary.put("programs", json.intValue(total))
|   summary.put("passed", json.intValue(len(good)))
|   summary.put("sum", json.intValue(sum))
|   summary.put("checksum", json.intValue(checksum))
|   json.Value failures = json.arrayValue()
|   for o in byId
|   |   if !o.success and len(failures.items) < 2147483647: failures.add(json.stringValue(o.message))
|   summary.put("failures", failures)
|   echo(json.pretty(summary, 2))
|
|   i64 passed = json.stringify(summary) |> readPassed? else -1
|   echo("round trip: passed = " + passed)
|   return 0

// ---------- tests: ms test tests/frontend/examples/stack_vm.ms ----------

[result<void>]arithmetic() @effects(state.mutate) @test
|   Machine m = Machine()
|   a ^= evaluate(m, "2 3 4 * +")?
|   assert(a == 14, "2 + 3 * 4")
|   b ^= evaluate(m, "2 10 pow")?
|   assert(b == 1024, "2 pow 10")
|   return ok()

[result<void>]bad_programs_are_errors() @effects(state.mutate) @test
|   Machine m = Machine()
|   assert_err(evaluate(m, "1 nope +"))
|   assert_err(evaluate(m, "+"))
|   assert_err(evaluate(m, "1 2"))
|   v ^= evaluate(m, "6 7 *")?
|   assert(v == 42, "6 * 7")
|   return ok()

[void]empty_stack_breaks_contract() @effects(state.mutate) @test
|   assert_panics([void]():
|   |   Stack<i64> s = Stack()
|   |   s.take()
|   )

[void]undefined_arithmetic_is_an_error() @effects(state.mutate) @test
|   Machine m = Machine()
|   assert_err(evaluate(m, "1 0 /"))
|   assert_err(evaluate(m, "1 0 %"))
|   assert_err(evaluate(m, "2 0 1 - pow"))
|   assert_err(evaluate(m, "1 64 shl"))

[result<void>]smallest_number_by_minus_one_wraps() @effects(state.mutate) @test
|   Machine m = Machine()
|   v ^= evaluate(m, "1 63 shl 0 1 - /")?
|   assert(v == -9223372036854775807 - 1, "wraps like the other operations")
|   return ok()

[void]unverified_bytecode_is_an_error() @effects(state.mutate) @test
|   Machine m = Machine()
|   assert_err(m.run([]))
|   assert_err(m.run([Instr(Op.Add, 0)]))
|   array<Instr> deep = []
|   for i in range(STACK_LIMIT + 1)
|   |   if len(deep) < 2147483647: push(deep, Instr(Op.Push, i))
|   assert_err(m.run(deep))
