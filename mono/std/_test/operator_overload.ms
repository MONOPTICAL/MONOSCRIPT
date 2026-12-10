[struct]TestStruct
|   i32 value = 0
|   [void]init(i32: value)
|   |   self.value = value
|   
|   [TestStruct]operator+(TestStruct: other)
|   |   return TestStruct(self.value + other.value)