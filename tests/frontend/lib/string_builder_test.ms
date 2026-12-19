// expect-output: ok
use
|> mono.tests
|> mono.core.strings

[void]empty_builder() @test
|   StringBuilder sb = StringBuilder()
|   assert_eq(sb.length(), 0)
|   assert_eq(sb.build(), "")
|   sb.append("")
|   array<char> empty = []
|   sb.append(empty)
|   assert_eq(sb.build(), "")

[void]reserve_preserves_content() @test
|   StringBuilder sb = StringBuilder(64)
|   assert(sb.capacity() >= 64)
|   assert_eq(sb.length(), 0)
|   sb.append("abc")
|   sb.reserve(256)
|   i32 cap = sb.capacity()
|   assert(cap >= 256)
|   sb.reserve(1)
|   assert_eq(sb.capacity(), cap)
|   assert_eq(sb.build(), "abc")

[void]lines_and_chars() @test
|   StringBuilder sb = StringBuilder("first")
|   sb.appendChar('!')
|   sb.appendLine()
|   sb.appendLine("second")
|   sb.appendLine("")
|   assert_eq(sb.build(), "first!\nsecond\n\n")

[void]utf8_bytes() @test
|   StringBuilder sb = StringBuilder("я")
|   sb.append("зык")
|   sb.appendChar(' ')
|   sb.append(toArray("🙂"))
|   assert_eq(sb.length(), 13)
|   assert_eq(sb.build(), "язык 🙂")

[void]append_copies_chars() @test
|   StringBuilder sb = StringBuilder("ab")
|   array<char> chars = ['c', 'd']
|   sb.append(chars)
|   chars[0] = 'x'
|   assert_eq(sb.build(), "abcd")
|   sb.append(sb.buffer)
|   assert_eq(sb.build(), "abcdabcd")

[void]snapshots_and_reuse() @test
|   StringBuilder sb = StringBuilder(128)
|   sb.append("hello")
|   string first = sb.build()
|   assert_eq(sb.build(), first)
|   sb.append(" world")
|   string second = sb.build()
|   i32 cap = sb.capacity()
|   sb.clear()
|   assert_eq(sb.capacity(), cap)
|   assert_eq(sb.length(), 0)
|   assert_eq(sb.build(), "")
|   sb.append("new")
|   gc_collect()
|   assert_eq(first, "hello")
|   assert_eq(second, "hello world")
|   assert_eq(sb.build(), "new")

[void]independent_builders() @test
|   StringBuilder a = StringBuilder()
|   StringBuilder b = StringBuilder()
|   a.append("a")
|   b.append("b")
|   assert_eq(a.build(), "a")
|   assert_eq(b.build(), "b")

[void]grow_buffer() @test
|   StringBuilder sb = StringBuilder(1)
|   for i in range(10000)
|   |   sb.append("ab")
|   |   sb.appendChar('c')
|   assert_eq(sb.length(), 30000)
|   assert(sb.capacity() >= sb.length())
|   string text = sb.build()
|   assert_eq(len(text), 30000)
|   for i in range(10000)
|   |   assert(text[i * 3] == 'a')
|   |   assert(text[i * 3 + 1] == 'b')
|   |   assert(text[i * 3 + 2] == 'c')

[void]negative_init()
|   _ ^= StringBuilder(-1)

[void]negative_reserve()
|   StringBuilder sb = StringBuilder()
|   sb.reserve(-1)

[void]nul_in_output()
|   StringBuilder sb = StringBuilder()
|   sb.appendChar(0->char)
|   _ ^= sb.build()

[void]invalid_capacity() @test
|   assert_panics(negative_init)
|   assert_panics(negative_reserve)

[void]reject_nul() @test
|   assert_panics(nul_in_output)

[i32]main()
|   StringBuilder sb = StringBuilder(32)
|   sb.append("foo")
|   sb.appendChar(':')
|   sb.appendLine("42")
|   string before = sb.build()
|   sb.clear()
|   sb.append(toArray("ok"))
|   assert_eq(before, "foo:42\n")
|   echo(sb.build())
|   return 0
