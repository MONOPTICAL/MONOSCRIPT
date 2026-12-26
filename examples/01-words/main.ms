// Считает, какие слова встречаются в тексте чаще всего
use
|> mono.core.strings
|> mono.core.arrays

const i32 TOP = 3

// Из "Кот," делает "Кот": знаки препинания словом не считаются
[string]clean(string: word) @pure
|   string out = ""
|   for c in word
|   |   if c != '.' and c != ',' and c != '!': out += c
|   return out

[map<string, i32>]countWords(string: text)
|   map<string, i32> counts = {}
|   for line in strings.split(text, "\n")
|   |   for part in strings.split(line, " ")
|   |   |   // Труба: результат слева становится первым аргументом справа
|   |   |   string word = part |> clean |> strings.lower
|   |   |   if word == "": continue
|   |   |   if has(counts, word): counts[word] = counts[word] + 1
|   |   |   else: counts[word] = 1
|   return counts

// Полоска из решёток нужной длины
[string]bar(i32: n) @pure
|   string out = ""
|   for i in range(n)
|   |   out += "#"
|   return out

[i32]main()
|   // Строка на несколько строк: всё после \\ берётся как есть
|   string text =
|   |   \\the cat saw the dog, the dog saw the bird,
|   |   \\and The bird saw nothing. Poor cat!

|   map<string, i32> counts = countWords(text)

|   // sort умеет только по возрастанию, поэтому сортируем количества и идём с конца
|   array<i32> sizes = []
|   for word in counts
|   |   if !arrays.contains(sizes, counts[word]): push(sizes, counts[word])
|   arrays.sort(sizes)
|   arrays.reverse(sizes)

|   i32 shown = 0
|   for size in sizes
|   |   for word in counts          // ключи идут в том порядке, в котором их добавили
|   |   |   if counts[word] != size or shown == TOP: continue
|   |   |   echo(bar(size) + " " + word + " " + size)
|   |   |   shown += 1

|   // Лямбда запоминает переменные вокруг себя: тут minimum
|   i32 minimum = 4
|   array<string> words = []
|   for word in counts
|   |   push(words, word)
|   array<string> long = words |> arrays.filter([i1](string: w) -> len(w) >= minimum)
|   string first = "none"
|   if len(long) > 0: first = long[0]
|   echo("words: " + len(counts) + ", long: " + len(long) + ", first long: " + first)
|   return 0
