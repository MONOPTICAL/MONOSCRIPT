// expect-runtime-error: match: the value is not a member of its enum at line 9
[enum]Status
|   Running
|   Stopped

// Число в enum кастуется без проверки, поэтому и у полного match может не найтись ветки
[i32]main()
|   Status s = 7->Status
|   match s
|   |   Status.Running: return 1
|   |   Status.Stopped: return 2
