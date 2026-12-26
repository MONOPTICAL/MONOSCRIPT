// expect: ok
// Явный отказ от результата разрешён и в @strict
[result<void>]save()
|   return err("no")
[void]main() @strict @effects()
|   _ ^= save()
