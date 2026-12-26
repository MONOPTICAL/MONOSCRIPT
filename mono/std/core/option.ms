// A value that may be absent. Like any struct it is shared by reference, use copy for an independent one
[struct]Option<T>
|   late T value
|
|   // Whether there is a value
|   [i1]hasValue() @pure
|   |   return defined self.value
|
|   // Stores a value
|   [void]set(T: value)
|   |   self.value = value
|
|   // The value. An empty option panics
|   [T]unwrap()
|   |   if !defined self.value
|   |   |   panic("Option is empty")
|   |   return self.value
|
|   // The value, or fallback if the option is empty
|   [T]unwrapOr(T: fallback)
|   |   if !defined self.value: return fallback
|   |   return self.value
|
|   // Removes the value
|   [void]reset()
|   |   unset self.value
