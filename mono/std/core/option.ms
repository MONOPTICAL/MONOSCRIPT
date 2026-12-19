[struct]Option<T>
|   late T value
|
|   [i1]hasValue() @pure
|   |   return defined self.value
|
|   [void]set(T: value)
|   |   self.value = value
|
|   [T]unwrap()
|   |   if !defined self.value
|   |   |   panic("Option is empty")
|   |   return self.value
|
|   [T]unwrapOr(T: fallback)
|   |   if !defined self.value: return fallback
|   |   return self.value
|
|   [void]reset()
|   |   unset self.value
