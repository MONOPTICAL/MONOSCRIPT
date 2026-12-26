// Калькулятор: превращает "2 + 3 * (4 - 1)" в дерево и считает его
use
|> mono.core.option

[enum]Kind
|   Number
|   Operation

// Узел дерева. Option нужен потому, что у числа детей нет
[struct]Node
|   Kind kind = Kind.Number
|   f64 value = 0.0
|   char op = ' '
|   Option<Node> left = Option()
|   Option<Node> right = Option()

[Node]number(f64: value)
|   Node node = Node()
|   node.value = value
|   return node

[Node]operation(char: op, Node: left, Node: right)
|   Node node = Node()
|   node.kind = Kind.Operation
|   node.op = op
|   node.left.set(left)
|   node.right.set(right)
|   return node

// Идёт по тексту слева направо. Каждый метод разбирает свой уровень важности:
//   sum      + и -, самое слабое
//   product  * и /
//   atom     число или выражение в скобках, самое сильное
[struct]Parser
|   string text = ""
|   i32 at = 0

|   // Следующий символ, пробелы пропускаем. '\n' значит, что текст кончился
|   [char]peek()
|   |   while self.at < len(self.text) and self.text[self.at] == ' '
|   |   |   self.at += 1
|   |   if self.at >= len(self.text): return '\n'
|   |   return self.text[self.at]

|   [result<Node>]atom()
|   |   char c = self.peek()
|   |   if c == '('
|   |   |   self.at += 1
|   |   |   Node inside = self.sum()?
|   |   |   if self.peek() != ')': return err(1, "expected )")
|   |   |   self.at += 1
|   |   |   return ok(inside)
|   |   if c < '0' or c > '9': return err(2, "expected a number at " + self.at)
|   |   f64 value = 0.0
|   |   while self.at < len(self.text) and self.text[self.at] >= '0' and self.text[self.at] <= '9'
|   |   |   value = value * 10.0 + (self.text[self.at]->i32 - '0'->i32)
|   |   |   self.at += 1
|   |   return ok(number(value))

|   [result<Node>]product()
|   |   Node left = self.atom()?
|   |   while self.peek() == '*' or self.peek() == '/'
|   |   |   char op = self.peek()
|   |   |   self.at += 1
|   |   |   left = operation(op, left, self.atom()?)
|   |   return ok(left)

|   [result<Node>]sum()
|   |   Node left = self.product()?
|   |   while self.peek() == '+' or self.peek() == '-'
|   |   |   char op = self.peek()
|   |   |   self.at += 1
|   |   |   left = operation(op, left, self.product()?)
|   |   return ok(left)

// Что делает каждый знак: обычный map, только значения в нём функции
[map<char, func<f64, f64, f64>>]operations()
|   map<char, func<f64, f64, f64>> table = {}
|   table['+'] = [f64](f64: a, f64: b) -> a + b
|   table['-'] = [f64](f64: a, f64: b) -> a - b
|   table['*'] = [f64](f64: a, f64: b) -> a * b
|   table['/'] = [f64](f64: a, f64: b) -> a / b
|   return table

[f64]evaluate(Node: node, map<char, func<f64, f64, f64>>: table)
|   if node.kind == Kind.Number: return node.value
|   f64 left = evaluate(node.left.unwrap(), table)
|   f64 right = evaluate(node.right.unwrap(), table)
|   return table[node.op](left, right)

[result<f64>]calculate(string: text)
|   Parser parser = Parser()
|   parser.text = text
|   Node tree = parser.sum()?
|   if parser.peek() != '\n': return err(3, "unexpected symbol at " + parser.at)
|   return ok(evaluate(tree, operations()))

[i32]main()
|   array<string> examples = ["2 + 3 * 4", "(2 + 3) * 4", "10 / 4 - 1", "2 + ", "(1 + 2", "7 7"]
|   for text in examples
|   |   result<f64> answer = calculate(text)
|   |   if answer.ok: echo(text + " = " + answer.value)
|   |   else: echo(text + "   error: " + answer.error)
|   return 0
