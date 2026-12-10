// enum внутри namespace модуля: тип shapes.Kind, значения shapes.Kind.Line, каст n->shapes.Kind
// expect-output: square 5
// expect-output: line 6 true
// expect-output: circle true
// expect-output: 2
use
|> shapes_lib

[string]describe(shapes.Kind: k)
|   return shapes.name(k)

[i32]main()
|   shapes.Shape s = shapes.Shape()
|   echo(shapes.name(s.kind) + " " + cstr(s.kind))
|   shapes.Kind k = shapes.Kind.Line
|   echo(describe(k) + " " + cstr(k->i32) + " " + cstr(k == shapes.Kind.Line))
|   shapes.Shape c = shapes.make(shapes.Kind.Circle)
|   echo(describe(c.kind) + " " + cstr((5->shapes.Kind) == shapes.Kind.Square))
|   array<shapes.Kind> all = [shapes.Kind.Circle, shapes.Kind.Line]
|   echo(cstr(len(all)))
|   return 0
