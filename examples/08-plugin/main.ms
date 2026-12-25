// Картинку рисует программа, а обрабатывает чужой код на C. Он в песочнице, поэтому unsafe не нужен
use image

const i32 WIDTH = 24
const i32 HEIGHT = 9

// Белый прямоугольник на чёрном фоне, одна точка это один байт
[array<u8>]draw()
|   array<u8> pixels = make<u8>(WIDTH * HEIGHT)
|   for y in range(2, 7)
|   |   for x in range(6, 18)
|   |   |   pixels[y * WIDTH + x] = 255
|   return pixels

[void]show(string: title, array<u8>: pixels)
|   if len(pixels) < WIDTH * HEIGHT: return
|   string shades = " .:-=+*#%@"          // от тёмного к светлому
|   echo(title)
|   for y in range(HEIGHT)
|   |   string line = ""
|   |   for x in range(WIDTH)
|   |   |   line += shades[pixels[y * WIDTH + x]->i32 * 9 / 255]
|   |   echo("|" + line + "|")

[result<void>]run()
|   array<u8> picture = draw()
|   show("original", picture)
|   // Плагин получает копию картинки, а после вызова она возвращается на место уже изменённой
|   // Что значит число из blur, решил автор библиотеки: тут 1 это нехватка памяти
|   if image.blur(picture, WIDTH, HEIGHT)? != 0: return err(1, "not enough memory")
|   show("blur", picture)
|   image.invert(picture, len(picture))?
|   show("blur + invert", picture)
|   return ok()

[i32]main()
|   run()? else: echo("plugin failed: " + error.error); return 1

|   echo("now the plugin attacks:")
|   array<string> names = ["wild write", "endless loop", "abort"]
|   for how in range(len(names))
|   |   result<i32> r = image.attack(how)
|   |   echo("  " + names[how] + ": " + r.error)
|   echo("the program is still alive")
|   return 0
