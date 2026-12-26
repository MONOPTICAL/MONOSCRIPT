// expect-output: ok
// URL: разбор и сборка туда-обратно, относительные ссылки из RFC 3986 (раздел 5.4), параметры с повторами, кодирование
use mono.tests, mono.net.url

[result<void>]parts()
|   url.Url u = url.parse("HTTPS://me:pw@Example.COM:8443/a%2Fb/c;v=1?x=1&x=2#top")?
|   assert_eq(u.scheme, "https")
|   assert_eq(u.user, "me:pw")
|   assert_eq(u.host, "example.com")
|   assert_eq(u.port, 8443)
|   assert_eq(u.path, "/a%2Fb/c;v=1")
|   assert_eq(u.query, "x=1&x=2")
|   assert_eq(u.fragment, "top")
|   assert_eq(u.target(), "/a%2Fb/c;v=1?x=1&x=2")
|   array<string> segments = u.segments()?
|   assert_eq(segments[0], "a/b")
|   assert_eq(segments[1], "c;v=1")
|   url.Url six = url.parse("http://[2001:DB8::1]:80/")?
|   assert_eq(six.host, "2001:db8::1")
|   assert_eq(six.hostPort(), "[2001:db8::1]:80")
|   url.Url bare = url.parse("https://a")?
|   assert_eq(bare.effectivePort(), 443)
|   assert_eq(bare.target(), "/")
|   url.Url plain = url.parse("http://a/x")?
|   assert(plain.sameOrigin(url.parse("http://A:80/y")?))
|   assert(!plain.sameOrigin(bare))
|   return ok()

[result<void>]roundTrip()
|   array<string> same = ["http://a", "http://a/", "http://a?", "http://a#", "http://a/b?c#d", "http://[::1]:8080/x", "mailto:a@b.c", "file:///etc/hosts", "/a/b", "../a?b", "?x=1", "#f", "", "//host/p", "a/b:c", "http://a:0/", "urn:x:y"]
|   for text in same
|   |   url.Url parsed = url.parse(text)?
|   |   assert_eq(parsed.text(), text)
|   // Собранный руками путь не превращается в хост или схему
|   url.Url u = url.Url()
|   u.path = "//evil/x"
|   assert_eq(u.text(), "/.//evil/x")
|   u.path = "a:b"
|   assert_eq(u.text(), "./a:b")
|   u.host = "h"
|   u.path = "p"
|   assert_eq(u.text(), "//h/p")
|   return ok()

[void]rejected()
|   array<string> bad = ["http://a b/", "http://a/\\b", "http://a/%zz", "http://a/%4", "http://a:99999/", "http://a:x/", "http://a:1:2/", "http://[::1/", "http://[::1]x/", "http://[1234]/", "http://a@b@c/", "1http://a", "http://a/п", "http://a/\r\nX", "http://a%2eb/", "http://a/[x]", "http://a/?x=[1]", "http://a/#x#y", "://a", "http://a/{x}"]
|   for text in bad
|   |   if url.parse(text).ok: panic("accepted " + text)

[result<void>]references()
|   url.Url base = url.parse("http://a/b/c/d;p?q")?
|   array<string> cases = ["g:h", "g:h", "g", "http://a/b/c/g", "./g", "http://a/b/c/g", "g/", "http://a/b/c/g/", "/g", "http://a/g", "//g", "http://g", "?y", "http://a/b/c/d;p?y", "g?y", "http://a/b/c/g?y", "#s", "http://a/b/c/d;p?q#s", "g#s", "http://a/b/c/g#s", "g?y#s", "http://a/b/c/g?y#s", ";x", "http://a/b/c/;x", "g;x?y#s", "http://a/b/c/g;x?y#s", "", "http://a/b/c/d;p?q", ".", "http://a/b/c/", "./", "http://a/b/c/", "..", "http://a/b/", "../", "http://a/b/", "../g", "http://a/b/g", "../..", "http://a/", "../../", "http://a/", "../../g", "http://a/g", "../../../g", "http://a/g", "/./g", "http://a/g", "/../g", "http://a/g", "g.", "http://a/b/c/g.", "..g", "http://a/b/c/..g", "./../g", "http://a/b/g", "./g/.", "http://a/b/c/g/", "g/./h", "http://a/b/c/g/h", "g/../h", "http://a/b/c/h", "g;x=1/./y", "http://a/b/c/g;x=1/y", "g?y/../x", "http://a/b/c/g?y/../x", "http://x/../y", "http://x/y"]
|   for i in range(len(cases) / 2)
|   |   url.Url found = url.resolve(base, cases[i * 2])?
|   |   assert_eq(found.text(), cases[i * 2 + 1])
|   url.Url rootless = url.resolve(url.parse("http://a")?, "g")?
|   assert_eq(rootless.text(), "http://a/g")
|   assert_eq(url.resolve(url.parse("/a")?, "g").ok, false)
|   return ok()

[result<void>]query()
|   url.Query q = url.parseQuery("a=1&b=x+y&a=2%263&empty=&flag&&%D0%BF=%D1%8F")?
|   assert_eq(len(q.items), 6)
|   array<string> all = q.all("a")
|   assert_eq(len(all), 2)
|   assert_eq(all[1], "2&3")
|   assert_eq(q.get("a")?, "1")
|   assert_eq(q.get("b")?, "x y")
|   assert_eq(q.get("flag")?, "")
|   assert_eq(q.get("п")?, "я")
|   assert_eq(q.get("none").ok, false)
|   assert_eq(q.text(), "a=1&b=x%20y&a=2%263&empty=&flag=&%D0%BF=%D1%8F")
|   q.set("a", "+")
|   assert_eq(len(q.all("a")), 1)
|   url.Url u = url.parse("http://a/")?
|   u.setParams(q)
|   url.Query again = u.params()?
|   assert_eq(again.get("a")?, "+")
|   assert_eq(url.parseQuery("a=%").ok, false)
|   assert_eq(url.parseQuery("a=%00").ok, false)
|   assert_eq(url.parseQuery("a=%ff").ok, false)
|   return ok()

[result<void>]run()
|   parts()?
|   roundTrip()?
|   rejected()
|   references()?
|   query()?
|   assert_eq(url.encode("a b/ю~"), "a%20b%2F%D1%8E~")
|   assert_eq(url.encodeSegment("a/b?c:d"), "a%2Fb%3Fc:d")
|   assert_eq(url.decode("a%2fb+c")?, "a/b+c")
|   return ok()

[i32]main()
|   run()? else: echo(error.error); return 1
|   echo("ok")
|   return 0
