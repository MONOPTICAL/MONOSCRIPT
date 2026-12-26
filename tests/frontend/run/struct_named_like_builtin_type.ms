// expect-output: 28
// Компилятор сверял только начало имени: mapper принимался за map<...>
[struct]mapper
|   i32 v = 4

[mapper]make_mapper()
|   return mapper()

[struct]arrayView
|   i32 v = 4

[arrayView]make_arrayView()
|   return arrayView()

[struct]function
|   i32 v = 4

[function]make_function()
|   return function()

[struct]resultSet
|   i32 v = 4

[resultSet]make_resultSet()
|   return resultSet()

[struct]taskList
|   i32 v = 4

[taskList]make_taskList()
|   return taskList()

[struct]chance
|   i32 v = 4

[chance]make_chance()
|   return chance()

[struct]ptrace
|   i32 v = 4

[ptrace]make_ptrace()
|   return ptrace()

[i32]main()
|   i32 total = 0
|   mapper ma = mapper()
|   dma ^= make_mapper()
|   array<mapper> lma = [ma, dma]
|   map<string, mapper> mma = {"a": copy(lma[1])}
|   total += mma["a"].v
|   arrayView ar = arrayView()
|   dar ^= make_arrayView()
|   array<arrayView> lar = [ar, dar]
|   map<string, arrayView> mar = {"a": copy(lar[1])}
|   total += mar["a"].v
|   function fu = function()
|   dfu ^= make_function()
|   array<function> lfu = [fu, dfu]
|   map<string, function> mfu = {"a": copy(lfu[1])}
|   total += mfu["a"].v
|   resultSet re = resultSet()
|   dre ^= make_resultSet()
|   array<resultSet> lre = [re, dre]
|   map<string, resultSet> mre = {"a": copy(lre[1])}
|   total += mre["a"].v
|   taskList ta = taskList()
|   dta ^= make_taskList()
|   array<taskList> lta = [ta, dta]
|   map<string, taskList> mta = {"a": copy(lta[1])}
|   total += mta["a"].v
|   chance ch = chance()
|   dch ^= make_chance()
|   array<chance> lch = [ch, dch]
|   map<string, chance> mch = {"a": copy(lch[1])}
|   total += mch["a"].v
|   ptrace pt = ptrace()
|   dpt ^= make_ptrace()
|   array<ptrace> lpt = [pt, dpt]
|   map<string, ptrace> mpt = {"a": copy(lpt[1])}
|   total += mpt["a"].v
|   echo(cstr(total))
|   return 0
