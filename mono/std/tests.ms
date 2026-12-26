// Fails the test if cond is false
[void]assert(i1: cond)
|   if !cond
|   |   panic("assertion failed") 

// Fails the test with this message if cond is false
[void]assert(i1: cond, string: msg)
|   if !cond
|   |   panic(msg)

// Fails the test if the values differ, and shows both
[void]assert_eq<T>(T: got, T: want)
|   if got != want
|   |   panic("expected " + want + ", got " + got)

// Fails the test with this message
[void]fail(string: msg)
|   panic(msg)

// Fails the test if r is ok and not an error
[void]assert_err<T>(result<T>: r)
|   if ?r
|   |   panic("expected error, got ok")

// Fails the test if f finishes without a panic
[void]assert_panics(func<void>: f)
|   attempt
|   |   f()
|   panic info
|   |   return
|   
|   panic("expected panic, nothing happened")