// Функции, которые сами говорят, что им можно дать и что они обещают

const i32 SIZE = 8

// requires: что должно быть правдой до вызова. ensures: что функция обещает после.
// @pure: только считает. Напечатать что-то или поменять чужие данные компилятор не даст
[i32]clamp(i32: x, i32: low, i32: high) @pure
|   requires low <= high
|   ensures result >= low and result <= high
|   if x < low: return low
|   if x > high: return high
|   return x

// old(...) это значение до вызова
[void]append(array<i32>: items, i32: x)
|   requires len(items) < SIZE
|   ensures len(items) == old(len(items)) + 1
|   push(items, x)

// @effects: полный список того, что функция делает наружу. Печатать можно, читать файлы уже нет
[void]show(string: text) @effects(io.stdout)
|   echo(text)

// state.mutate: append меняет массив, который ей передали
[i32]main() @effects(io.stdout, state.mutate)
|   show("clamp " + clamp(250, 0, 100))

|   array<i32> items = []
|   attempt
|   |   for i in range(20)
|   |   |   append(items, i)
|   panic info
|   |   show("stopped at " + len(items) + ": " + info.message)
|   return 0
