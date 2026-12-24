// expect-error: 2: Template Node keeps creating copies of itself with new types
[struct]Node<T>
|   array<Node<array<T>>> kids = []

[i32]main()
|   Node<i32> n = Node()
|   return 0
