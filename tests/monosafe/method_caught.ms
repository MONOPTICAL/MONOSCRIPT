use mono.tests

[struct]Stack<T>
|   array<T> items = []
|   [T]take()
|   |   requires len(self.items) > 0
|   |   ensures len(self.items) == old(len(self.items)) - 1
|   |   return pop(self.items)

[void]empty_stack_breaks_contract() @test
|   assert_panics([void]():
|   |   Stack<i64> s = Stack()
|   |   s.take()
|   )

[i32]main()
|   return 0
