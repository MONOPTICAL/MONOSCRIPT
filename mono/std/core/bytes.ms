[struct]bytes
|   array<u8> data = ms_bytes_zeroed(0)
|   
|   // Создаёт массив байт заданной длины, заполненный нулями
|   [void]init(i32: length)
|   |   self.data = ms_bytes_zeroed(length)
|   
|   // Устанавливает значение байта по индексу, возвращает ошибку, если индекс вне диапазона
|   [result<void>]set(i32: index, u8: value)
|   |   if index < 0 or index >= len(self.data)
|   |   |   return err("index out of bounds")
|   |   self.data[index] = value
|   |   return ok()
| 
|   // Возвращает байт по индексу, если индекс в пределах диапазона
|   [result<u8>]get(i32: index) @pure
|   |   if index < 0 or index >= len(self.data)
|   |   |   return err("index out of bounds")
|   |   return ok(self.data[index])
|   
|   // Возвращает длину массива байт
|   [i32]length() @pure
|   |   return len(self.data)
|   
|   // Изменяет длину массива байт, сохраняя существующие данные и заполняя новые нулями
|   [result<void>]resize(i32: newLength)
|   |   if newLength < 0
|   |   |   return err("new length out of bounds")
|   |   self.data = ms_bytes_resize(self.data, newLength)
|   |   return ok()
|   
|   // Копирует байты из other в отдельный массив, без общей памяти
|   [void]copy(bytes: other)
|   |   self.data = copy(other.data)
|   
|   // Дописывает байт в конец: push растит ёмкость удвоением, амортизированно O(1)
|   [void]append(u8: value)
|   |   push(self.data, value)
|   
|   // Дописывает массив в конец одним memcpy, ёмкость растёт удвоением
|   [void]append(array<u8>: arr)
|   |   ms_bytes_append(self.data, arr)
|   
|   // Дописывает другой объект bytes в конец текущего
|   [void]append(bytes: other)
|   |   self.append(other.data)
|   
|   // Новый bytes с копией байт [start, end)
|   [result<bytes>]slice(i32: start, i32: end)
|   |   if start < 0 or end > len(self.data) or start > end
|   |   |   return err("slice out of bounds")
|   |   bytes result = bytes()
|   |   result.data = ms_bytes_slice(self.data, start, end)
|   |   return ok(result)
|   
|   // Одинаковые длина и содержимое
|   [i1]operator==(bytes: other) @pure
|   |   return ms_bytes_eq(self.data, other.data)
|   
|   [i1]eq(bytes: other) @pure
|   |   return self == other
|   
|   [i1]operator!=(bytes: other) @pure
|   |   return !ms_bytes_eq(self.data, other.data)
|   
|   // Индекс первого байта value или -1
|   [i32]indexOf(u8: value) @pure
|   |   return ms_bytes_index_of_byte(self.data, value)
|   
|   // Индекс первого вхождения needle или -1, пустой needle находится на 0
|   [i32]indexOf(bytes: needle) @pure
|   |   return ms_bytes_index_of(self.data, needle.data)
|   
|   // Заменяет содержимое байтами строки
|   [void]fromString(string: s)
|   |   self.data = ms_bytes_from_string(s)
|   
|   // Строка из байт, ошибка если внутри есть нулевой байт
|   [result<string>]toString()
|   |   return ms_bytes_to_string(self.data)
|
|   // Числа в байтах. BE (big-endian) это сетевой порядок: старший байт первым, LE наоборот.
|   // read/write по смещению возвращают ошибку, если число не помещается в буфер
|   
|   [result<u16>]readU16BE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 2
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 2, true)->u16)
|   
|   [result<void>]writeU16BE(i32: offset, u16: value)
|   |   if offset < 0 or offset > len(self.data) - 2
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 2, value, true)
|   |   return ok()
|   
|   [void]appendU16BE(u16: value)
|   |   ms_bytes_append_uint(self.data, 2, value, true)
|   
|   [result<u16>]readU16LE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 2
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 2, false)->u16)
|   
|   [result<void>]writeU16LE(i32: offset, u16: value)
|   |   if offset < 0 or offset > len(self.data) - 2
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 2, value, false)
|   |   return ok()
|   
|   [void]appendU16LE(u16: value)
|   |   ms_bytes_append_uint(self.data, 2, value, false)
|   
|   [result<u32>]readU32BE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 4
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 4, true)->u32)
|   
|   [result<void>]writeU32BE(i32: offset, u32: value)
|   |   if offset < 0 or offset > len(self.data) - 4
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 4, value, true)
|   |   return ok()
|   
|   [void]appendU32BE(u32: value)
|   |   ms_bytes_append_uint(self.data, 4, value, true)
|   
|   [result<u32>]readU32LE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 4
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 4, false)->u32)
|   
|   [result<void>]writeU32LE(i32: offset, u32: value)
|   |   if offset < 0 or offset > len(self.data) - 4
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 4, value, false)
|   |   return ok()
|   
|   [void]appendU32LE(u32: value)
|   |   ms_bytes_append_uint(self.data, 4, value, false)
|   
|   [result<u64>]readU64BE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 8
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 8, true)->u64)
|   
|   [result<void>]writeU64BE(i32: offset, u64: value)
|   |   if offset < 0 or offset > len(self.data) - 8
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 8, value, true)
|   |   return ok()
|   
|   [void]appendU64BE(u64: value)
|   |   ms_bytes_append_uint(self.data, 8, value, true)
|   
|   [result<u64>]readU64LE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 8
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 8, false)->u64)
|   
|   [result<void>]writeU64LE(i32: offset, u64: value)
|   |   if offset < 0 or offset > len(self.data) - 8
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 8, value, false)
|   |   return ok()
|   
|   [void]appendU64LE(u64: value)
|   |   ms_bytes_append_uint(self.data, 8, value, false)
|
|   // Знаковые числа и числа с плавающей точкой, IEEE 754. nan проходит туда и обратно вместе со своими битами
|
|   [result<i16>]readI16BE(i32: offset) @pure
|   |   u16 raw = self.readU16BE(offset)?
|   |   i16 value = raw->i16
|   |   return ok(value)
|
|   [result<void>]writeI16BE(i32: offset, i16: value)
|   |   u16 raw = value->u16
|   |   return self.writeU16BE(offset, raw)
|
|   [void]appendI16BE(i16: value)
|   |   u16 raw = value->u16
|   |   self.appendU16BE(raw)
|
|   [result<i32>]readI32BE(i32: offset) @pure
|   |   u32 raw = self.readU32BE(offset)?
|   |   i32 value = raw->i32
|   |   return ok(value)
|
|   [result<void>]writeI32BE(i32: offset, i32: value)
|   |   u32 raw = value->u32
|   |   return self.writeU32BE(offset, raw)
|
|   [void]appendI32BE(i32: value)
|   |   u32 raw = value->u32
|   |   self.appendU32BE(raw)
|
|   [result<i64>]readI64BE(i32: offset) @pure
|   |   u64 raw = self.readU64BE(offset)?
|   |   i64 value = raw->i64
|   |   return ok(value)
|
|   [result<void>]writeI64BE(i32: offset, i64: value)
|   |   u64 raw = value->u64
|   |   return self.writeU64BE(offset, raw)
|
|   [void]appendI64BE(i64: value)
|   |   u64 raw = value->u64
|   |   self.appendU64BE(raw)
|
|   [result<float>]readF32BE(i32: offset) @pure
|   |   u32 raw = self.readU32BE(offset)?
|   |   return ok(ms_f32_from_bits(raw))
|
|   [result<void>]writeF32BE(i32: offset, float: value)
|   |   return self.writeU32BE(offset, ms_f32_bits(value))
|
|   [void]appendF32BE(float: value)
|   |   self.appendU32BE(ms_f32_bits(value))
|
|   [result<f64>]readF64BE(i32: offset) @pure
|   |   u64 raw = self.readU64BE(offset)?
|   |   return ok(ms_f64_from_bits(raw))
|
|   [result<void>]writeF64BE(i32: offset, f64: value)
|   |   return self.writeU64BE(offset, ms_f64_bits(value))
|
|   [void]appendF64BE(f64: value)
|   |   self.appendU64BE(ms_f64_bits(value))
|
|   [result<i16>]readI16LE(i32: offset) @pure
|   |   u16 raw = self.readU16LE(offset)?
|   |   i16 value = raw->i16
|   |   return ok(value)
|
|   [result<void>]writeI16LE(i32: offset, i16: value)
|   |   u16 raw = value->u16
|   |   return self.writeU16LE(offset, raw)
|
|   [void]appendI16LE(i16: value)
|   |   u16 raw = value->u16
|   |   self.appendU16LE(raw)
|
|   [result<i32>]readI32LE(i32: offset) @pure
|   |   u32 raw = self.readU32LE(offset)?
|   |   i32 value = raw->i32
|   |   return ok(value)
|
|   [result<void>]writeI32LE(i32: offset, i32: value)
|   |   u32 raw = value->u32
|   |   return self.writeU32LE(offset, raw)
|
|   [void]appendI32LE(i32: value)
|   |   u32 raw = value->u32
|   |   self.appendU32LE(raw)
|
|   [result<i64>]readI64LE(i32: offset) @pure
|   |   u64 raw = self.readU64LE(offset)?
|   |   i64 value = raw->i64
|   |   return ok(value)
|
|   [result<void>]writeI64LE(i32: offset, i64: value)
|   |   u64 raw = value->u64
|   |   return self.writeU64LE(offset, raw)
|
|   [void]appendI64LE(i64: value)
|   |   u64 raw = value->u64
|   |   self.appendU64LE(raw)
|
|   [result<float>]readF32LE(i32: offset) @pure
|   |   u32 raw = self.readU32LE(offset)?
|   |   return ok(ms_f32_from_bits(raw))
|
|   [result<void>]writeF32LE(i32: offset, float: value)
|   |   return self.writeU32LE(offset, ms_f32_bits(value))
|
|   [void]appendF32LE(float: value)
|   |   self.appendU32LE(ms_f32_bits(value))
|
|   [result<f64>]readF64LE(i32: offset) @pure
|   |   u64 raw = self.readU64LE(offset)?
|   |   return ok(ms_f64_from_bits(raw))
|
|   [result<void>]writeF64LE(i32: offset, f64: value)
|   |   return self.writeU64LE(offset, ms_f64_bits(value))
|
|   [void]appendF64LE(f64: value)
|   |   self.appendU64LE(ms_f64_bits(value))
