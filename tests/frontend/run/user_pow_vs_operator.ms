// expect-output: 32.0 1.0
// expect-output: 111.0 222.0
// LLVM зовёт pow и fmod из C по имени, свои функции с такими именами операторам не мешают.
// Рекурсия нужна, чтобы оптимизатор не встроил функции и имя дожило до машинного кода
[f64]pow(f64: a, f64: b)
|   if a > 1000.0: return pow(a / 2.0, b) + 1.0
|   return 111.0

[f64]fmod(f64: a, f64: b)
|   if a > 1000.0: return fmod(a / 2.0, b) + 1.0
|   return 222.0

[i32]main()
|   array<f64> v = [2.0, 5.0]
|   push(v, 0.0)
|   echo(cstr(v[0] ** v[1]) + " " + cstr(v[1] % v[0]))
|   echo(cstr(pow(v[0], v[1])) + " " + cstr(fmod(v[0], v[1])))
|   return 0
