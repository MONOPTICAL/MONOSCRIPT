// expect-output: stopped
// expect-output: failed
// expect-output: other
// expect-output: 2 1
// expect-output: once
// expect-output: json null
// expect-output: match is a name
// expect-output: 3
// expect-quiet
[enum]Status
|   Running
|   Stopped
|   Failed = 7

[namespace]json
|   [enum]Kind
|   |   Null
|   |   Text
|   [string]name(Kind: kind)
|   |   match kind
|   |   |   Kind.Null: return "json null"
|   |   |   Kind.Text: return "json text"

// return после match, разобравшего всё, не нужен
[string]describe(Status: status) @pure
|   match status
|   |   Status.Running: return "running"
|   |   Status.Stopped: return "stopped"
|   |   Status.Failed:  return "failed"

[string]strictly(Status: status) @strict
|   final string text
|   match status
|   |   Status.Running
|   |   |   text = "run"
|   |   // комментарий между ветками
|   |   else
|   |   |   text = "other"
|   return text

[Status]next()
|   echo("once")
|   return Status.Failed

[i32]match(i32: x)
|   return x + 1

[T]same<T>(T: x, Status: s)
|   match s
|   |   Status.Running: return x
|   |   else: return x

[i32]main()
|   echo(describe(Status.Stopped))
|   echo(describe(Status.Failed))
|   echo(strictly(Status.Stopped))
|   i32 running = 0
|   i32 left = 0
|   array<Status> all = [Status.Running, Status.Stopped, Status.Running, Status.Failed, Status.Running]
|   for s in all
|   |   match s
|   |   |   Status.Running: running += 1
|   |   |   Status.Stopped: continue
|   |   |   Status.Failed: break
|   |   left += 1
|   echo("" + running + " " + (left - 1))
|   match next()
|   |   Status.Running: echo("wrong")
|   |   Status.Failed
|   |   |   match json.Kind.Null
|   |   |   |   json.Kind.Null: echo(json.name(json.Kind.Null))
|   |   |   |   json.Kind.Text: echo("wrong")
|   |   Status.Stopped: echo("wrong")
|   string name = "match is a name"
|   echo(same(name, Status.Stopped))
|   echo("" + match(2))
|   return 0
