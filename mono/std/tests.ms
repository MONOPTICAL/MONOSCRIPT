// mono/std/testing.ms
[void]assert(i1: cond)
|   if !cond
|   |   panic("assertion failed") 

[void]assert(i1: cond, string: msg)
|   if !cond
|   |   panic(msg)

[void]assert_eq<T>(T: got, T: want)
|   if got != want
|   |   panic("expected " + want + ", got " + got)

[void]fail(string: msg)
|   panic(msg)

[void]assert_err<T>(result<T>: r)
|   if ?r
|   |   panic("expected error, got ok")

[void]assert_panics(func<void>: f)
|   attempt
|   |   f()
|   panic info
|   |   return
|   
|   panic("expected panic, nothing happened")