// target: windows
// expect-error: expected u32, got string
// С target: windows проверяется ветка Windows, а ветка Linux выпадает до разбора
comptime if target.os == "windows"
|   [extern]k("kernel32")
|   |   [void]Sleep(u32: milliseconds)
comptime if target.os == "linux"
|   [extern]k("c")
|   |   [u32]sleep(u32: seconds)

[void]pause()
|   unsafe
|   |   comptime if target.os == "windows"
|   |   |   k.Sleep("oops")
|   |   comptime if target.os == "linux"
|   |   |   k.sleep(1)

[i32]main()
|   pause()
|   return 0
