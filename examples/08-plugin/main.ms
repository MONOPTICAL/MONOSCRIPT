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

// Песочница бережёт память, но не обещает верный ответ. Размер проверяем сами, до того как рисовать
[result<array<u8>>]checked(result<array<u8>>: answer)
|   array<u8> pixels = answer?
|   if len(pixels) != WIDTH * HEIGHT: return err(1, "plugin returned a picture of a wrong size")
|   return ok(pixels)

[result<void>]run()
|   array<u8> picture = draw()
|   show("original", picture)
|   array<u8> soft = checked(image.blur(picture, WIDTH))?
|   show("blur", soft)
|   show("blur + invert", checked(image.invert(soft))?)
|   return ok()

[i32]main()
|   run()? else: echo("plugin failed: " + error.error); return 1

|   echo("now the plugin attacks:")
|   array<string> names = ["wild write", "endless loop", "abort", "own error"]
|   for how in range(len(names))
|   |   result<void> r = image.attack(how)
|   |   echo("  " + names[how] + ": " + r.error + ", code " + r.code)
|   echo("the program is still alive")
|   return 0
