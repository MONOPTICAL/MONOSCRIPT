// Верификатор сам находит, что счётчик цикла не выходит за свои границы
[i32]forward(string: s)
|   i32 i = 0
|   while i < len(s) and s[i] != '!'
|   |   i += 1
|   if i < len(s) and s[i] == '!': return i
|   return -1

[i32]backward(string: s)
|   i32 i = len(s)
|   while i > 0 and s[i - 1] == ' '
|   |   i -= 1
|   return i

[i32]nested(array<i32>: a)
|   i32 i = 0
|   i32 groups = 0
|   while i < len(a)
|   |   if a[i] == 0
|   |   |   i += 1
|   |   |   continue
|   |   groups += 1
|   |   while i < len(a) and a[i] != 0
|   |   |   i += 1
|   return groups

[array<u8>]paint()
|   array<u8> pixels = make<u8>(12)
|   for y in range(3)
|   |   for x in range(4)
|   |   |   pixels[y * 4 + x] = 200
|   return pixels

[i32]shade(array<u8>: pixels)
|   string shades = "0123456789"
|   i32 sum = 0
|   for i in range(len(pixels))
|   |   sum += shades[pixels[i]->i32 * 9 / 255]->i32
|   return sum

[array<string>]keys(map<string, i32>: all)
|   array<string> out = []
|   for key in all
|   |   push(out, key)
|   return out

[i32]main()
|   map<string, i32> all = {"a": 1}
|   return forward("ab!") + backward("ab  ") + nested([1, 1, 0, 2]) + len(paint()) + len(keys(all)) + shade([255]) - 76
