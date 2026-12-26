// expect-output: 1 2.5
// expect-output: 6 204
// Метод get у P из a и у P из b это разные функции. Раньше b звала get из a и читала не то поле
[i32]a()
|   [struct]P
|   |   i32 x = 1
|   |   [i32]get()
|   |   |   return self.x
|   return P().get()

[f64]b()
|   [struct]P
|   |   string s = "q"
|   |   f64 x = 2.5
|   |   [f64]get()
|   |   |   return self.x
|   return P().get()

[i32]main()
|   echo(cstr(a()) + " " + cstr(b()))
|   i32 first = 0
|   if 1 == 1
|   |   [struct]P
|   |   |   i32 x = 1
|   |   |   [i32]add(i32: n)
|   |   |   |   return self.x + n
|   |   |   [i32]add(string: n)
|   |   |   |   return self.x + len(n)
|   |   P p = P()
|   |   first = p.add(1) + p.add("abc")
|   if 1 == 1
|   |   [struct]P
|   |   |   i32 x = 100
|   |   |   [i32]add(i32: n)
|   |   |   |   return self.x + n
|   |   |   [i32]add(string: n)
|   |   |   |   return self.x + len(n)
|   |   P p = P()
|   |   echo(cstr(first) + " " + cstr(p.add(1) + p.add("abc")))
|   return 0
