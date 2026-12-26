// A growable buffer of bytes with typed reads and writes. BE is the big-endian (network) byte order, LE is little-endian
[struct]bytes
|   array<u8> data = ms_bytes_zeroed(0)
|   
|   // A buffer of length zero bytes
|   [void]init(i32: length)
|   |   self.data = ms_bytes_zeroed(length)
|   
|   // Replaces the byte at index. An index outside the buffer is an error
|   [result<void>]set(i32: index, u8: value)
|   |   if index < 0 or index >= len(self.data)
|   |   |   return err("index out of bounds")
|   |   self.data[index] = value
|   |   return ok()
| 
|   // The byte at index. An index outside the buffer is an error
|   [result<u8>]get(i32: index) @pure
|   |   if index < 0 or index >= len(self.data)
|   |   |   return err("index out of bounds")
|   |   return ok(self.data[index])
|   
|   // The number of bytes
|   [i32]length() @pure
|   |   return len(self.data)
|   
|   // Changes the length. Existing bytes stay, new ones are zero. A negative length is an error
|   [result<void>]resize(i32: newLength)
|   |   if newLength < 0
|   |   |   return err("new length out of bounds")
|   |   self.data = ms_bytes_resize(self.data, newLength)
|   |   return ok()
|   
|   // Replaces the content with a copy of other. The two do not share memory
|   [void]copy(bytes: other)
|   |   self.data = copy(other.data)
|   
|   // Adds one byte to the end. O(1) on average
|   [void]append(u8: value)
|   |   push(self.data, value)
|   
|   // Adds the bytes of an array to the end
|   [void]append(array<u8>: arr)
|   |   ms_bytes_append(self.data, arr)
|   
|   // Adds the bytes of another buffer to the end
|   [void]append(bytes: other)
|   |   self.append(other.data)
|   
|   // A new buffer with a copy of the bytes from start up to but not including end. Wrong bounds are an error
|   [result<bytes>]slice(i32: start, i32: end)
|   |   if start < 0 or end > len(self.data) or start > end
|   |   |   return err("slice out of bounds")
|   |   bytes result = bytes()
|   |   result.data = ms_bytes_slice(self.data, start, end)
|   |   return ok(result)
|   
|   // Whether both have the same length and the same bytes
|   [i1]operator==(bytes: other) @pure
|   |   return ms_bytes_eq(self.data, other.data)
|   
|   // The same as ==
|   [i1]eq(bytes: other) @pure
|   |   return self == other
|   
|   // Whether the length or any byte differs
|   [i1]operator!=(bytes: other) @pure
|   |   return !ms_bytes_eq(self.data, other.data)
|   
|   // The index of the first byte equal to value, or -1
|   [i32]indexOf(u8: value) @pure
|   |   return ms_bytes_index_of_byte(self.data, value)
|   
|   // The index where needle first occurs, or -1. An empty needle is found at 0
|   [i32]indexOf(bytes: needle) @pure
|   |   return ms_bytes_index_of(self.data, needle.data)
|   
|   // Replaces the content with the bytes of a string
|   [void]fromString(string: s)
|   |   self.data = ms_bytes_from_string(s)
|   
|   // The bytes as a string. Broken UTF-8 and a zero byte inside are errors
|   [result<string>]toString()
|   |   return ms_bytes_to_string(self.data)
|
|   // Числа в байтах. BE (big-endian) это сетевой порядок: старший байт первым, LE наоборот.
|   // read/write по смещению возвращают ошибку, если число не помещается в буфер
|   
|   // Reads an unsigned 16-bit integer (u16) from 2 big-endian bytes at offset. An error if they do not fit in the buffer
|   [result<u16>]readU16BE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 2
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 2, true)->u16)
|   
|   // Writes an unsigned 16-bit integer (u16) over 2 bytes at offset, big-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeU16BE(i32: offset, u16: value)
|   |   if offset < 0 or offset > len(self.data) - 2
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 2, value, true)
|   |   return ok()
|   
|   // Adds an unsigned 16-bit integer (u16) to the end as 2 big-endian bytes
|   [void]appendU16BE(u16: value)
|   |   ms_bytes_append_uint(self.data, 2, value, true)
|   
|   // Reads an unsigned 16-bit integer (u16) from 2 little-endian bytes at offset. An error if they do not fit in the buffer
|   [result<u16>]readU16LE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 2
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 2, false)->u16)
|   
|   // Writes an unsigned 16-bit integer (u16) over 2 bytes at offset, little-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeU16LE(i32: offset, u16: value)
|   |   if offset < 0 or offset > len(self.data) - 2
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 2, value, false)
|   |   return ok()
|   
|   // Adds an unsigned 16-bit integer (u16) to the end as 2 little-endian bytes
|   [void]appendU16LE(u16: value)
|   |   ms_bytes_append_uint(self.data, 2, value, false)
|   
|   // Reads an unsigned 32-bit integer (u32) from 4 big-endian bytes at offset. An error if they do not fit in the buffer
|   [result<u32>]readU32BE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 4
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 4, true)->u32)
|   
|   // Writes an unsigned 32-bit integer (u32) over 4 bytes at offset, big-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeU32BE(i32: offset, u32: value)
|   |   if offset < 0 or offset > len(self.data) - 4
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 4, value, true)
|   |   return ok()
|   
|   // Adds an unsigned 32-bit integer (u32) to the end as 4 big-endian bytes
|   [void]appendU32BE(u32: value)
|   |   ms_bytes_append_uint(self.data, 4, value, true)
|   
|   // Reads an unsigned 32-bit integer (u32) from 4 little-endian bytes at offset. An error if they do not fit in the buffer
|   [result<u32>]readU32LE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 4
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 4, false)->u32)
|   
|   // Writes an unsigned 32-bit integer (u32) over 4 bytes at offset, little-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeU32LE(i32: offset, u32: value)
|   |   if offset < 0 or offset > len(self.data) - 4
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 4, value, false)
|   |   return ok()
|   
|   // Adds an unsigned 32-bit integer (u32) to the end as 4 little-endian bytes
|   [void]appendU32LE(u32: value)
|   |   ms_bytes_append_uint(self.data, 4, value, false)
|   
|   // Reads an unsigned 64-bit integer (u64) from 8 big-endian bytes at offset. An error if they do not fit in the buffer
|   [result<u64>]readU64BE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 8
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 8, true)->u64)
|   
|   // Writes an unsigned 64-bit integer (u64) over 8 bytes at offset, big-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeU64BE(i32: offset, u64: value)
|   |   if offset < 0 or offset > len(self.data) - 8
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 8, value, true)
|   |   return ok()
|   
|   // Adds an unsigned 64-bit integer (u64) to the end as 8 big-endian bytes
|   [void]appendU64BE(u64: value)
|   |   ms_bytes_append_uint(self.data, 8, value, true)
|   
|   // Reads an unsigned 64-bit integer (u64) from 8 little-endian bytes at offset. An error if they do not fit in the buffer
|   [result<u64>]readU64LE(i32: offset) @pure
|   |   if offset < 0 or offset > len(self.data) - 8
|   |   |   return err("read out of bounds")
|   |   return ok(ms_bytes_read_uint(self.data, offset, 8, false)->u64)
|   
|   // Writes an unsigned 64-bit integer (u64) over 8 bytes at offset, little-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeU64LE(i32: offset, u64: value)
|   |   if offset < 0 or offset > len(self.data) - 8
|   |   |   return err("write out of bounds")
|   |   ms_bytes_write_uint(self.data, offset, 8, value, false)
|   |   return ok()
|   
|   // Adds an unsigned 64-bit integer (u64) to the end as 8 little-endian bytes
|   [void]appendU64LE(u64: value)
|   |   ms_bytes_append_uint(self.data, 8, value, false)
|
|   // Знаковые числа и числа с плавающей точкой, IEEE 754. nan проходит туда и обратно вместе со своими битами
|
|   // Reads a signed 16-bit integer (i16) from 2 big-endian bytes at offset. An error if they do not fit in the buffer
|   [result<i16>]readI16BE(i32: offset) @pure
|   |   u16 raw = self.readU16BE(offset)?
|   |   i16 value = raw->i16
|   |   return ok(value)
|
|   // Writes a signed 16-bit integer (i16) over 2 bytes at offset, big-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeI16BE(i32: offset, i16: value)
|   |   u16 raw = value->u16
|   |   return self.writeU16BE(offset, raw)
|
|   // Adds a signed 16-bit integer (i16) to the end as 2 big-endian bytes
|   [void]appendI16BE(i16: value)
|   |   u16 raw = value->u16
|   |   self.appendU16BE(raw)
|
|   // Reads a signed 32-bit integer (i32) from 4 big-endian bytes at offset. An error if they do not fit in the buffer
|   [result<i32>]readI32BE(i32: offset) @pure
|   |   u32 raw = self.readU32BE(offset)?
|   |   i32 value = raw->i32
|   |   return ok(value)
|
|   // Writes a signed 32-bit integer (i32) over 4 bytes at offset, big-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeI32BE(i32: offset, i32: value)
|   |   u32 raw = value->u32
|   |   return self.writeU32BE(offset, raw)
|
|   // Adds a signed 32-bit integer (i32) to the end as 4 big-endian bytes
|   [void]appendI32BE(i32: value)
|   |   u32 raw = value->u32
|   |   self.appendU32BE(raw)
|
|   // Reads a signed 64-bit integer (i64) from 8 big-endian bytes at offset. An error if they do not fit in the buffer
|   [result<i64>]readI64BE(i32: offset) @pure
|   |   u64 raw = self.readU64BE(offset)?
|   |   i64 value = raw->i64
|   |   return ok(value)
|
|   // Writes a signed 64-bit integer (i64) over 8 bytes at offset, big-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeI64BE(i32: offset, i64: value)
|   |   u64 raw = value->u64
|   |   return self.writeU64BE(offset, raw)
|
|   // Adds a signed 64-bit integer (i64) to the end as 8 big-endian bytes
|   [void]appendI64BE(i64: value)
|   |   u64 raw = value->u64
|   |   self.appendU64BE(raw)
|
|   // Reads a 32-bit floating point number (float) from 4 big-endian bytes at offset. An error if they do not fit in the buffer
|   [result<float>]readF32BE(i32: offset) @pure
|   |   u32 raw = self.readU32BE(offset)?
|   |   return ok(ms_f32_from_bits(raw))
|
|   // Writes a 32-bit floating point number (float) over 4 bytes at offset, big-endian. An error if they do not fit: the buffer does not
|   // grow
|   [result<void>]writeF32BE(i32: offset, float: value)
|   |   return self.writeU32BE(offset, ms_f32_bits(value))
|
|   // Adds a 32-bit floating point number (float) to the end as 4 big-endian bytes
|   [void]appendF32BE(float: value)
|   |   self.appendU32BE(ms_f32_bits(value))
|
|   // Reads a 64-bit floating point number (f64) from 8 big-endian bytes at offset. An error if they do not fit in the buffer
|   [result<f64>]readF64BE(i32: offset) @pure
|   |   u64 raw = self.readU64BE(offset)?
|   |   return ok(ms_f64_from_bits(raw))
|
|   // Writes a 64-bit floating point number (f64) over 8 bytes at offset, big-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeF64BE(i32: offset, f64: value)
|   |   return self.writeU64BE(offset, ms_f64_bits(value))
|
|   // Adds a 64-bit floating point number (f64) to the end as 8 big-endian bytes
|   [void]appendF64BE(f64: value)
|   |   self.appendU64BE(ms_f64_bits(value))
|
|   // Reads a signed 16-bit integer (i16) from 2 little-endian bytes at offset. An error if they do not fit in the buffer
|   [result<i16>]readI16LE(i32: offset) @pure
|   |   u16 raw = self.readU16LE(offset)?
|   |   i16 value = raw->i16
|   |   return ok(value)
|
|   // Writes a signed 16-bit integer (i16) over 2 bytes at offset, little-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeI16LE(i32: offset, i16: value)
|   |   u16 raw = value->u16
|   |   return self.writeU16LE(offset, raw)
|
|   // Adds a signed 16-bit integer (i16) to the end as 2 little-endian bytes
|   [void]appendI16LE(i16: value)
|   |   u16 raw = value->u16
|   |   self.appendU16LE(raw)
|
|   // Reads a signed 32-bit integer (i32) from 4 little-endian bytes at offset. An error if they do not fit in the buffer
|   [result<i32>]readI32LE(i32: offset) @pure
|   |   u32 raw = self.readU32LE(offset)?
|   |   i32 value = raw->i32
|   |   return ok(value)
|
|   // Writes a signed 32-bit integer (i32) over 4 bytes at offset, little-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeI32LE(i32: offset, i32: value)
|   |   u32 raw = value->u32
|   |   return self.writeU32LE(offset, raw)
|
|   // Adds a signed 32-bit integer (i32) to the end as 4 little-endian bytes
|   [void]appendI32LE(i32: value)
|   |   u32 raw = value->u32
|   |   self.appendU32LE(raw)
|
|   // Reads a signed 64-bit integer (i64) from 8 little-endian bytes at offset. An error if they do not fit in the buffer
|   [result<i64>]readI64LE(i32: offset) @pure
|   |   u64 raw = self.readU64LE(offset)?
|   |   i64 value = raw->i64
|   |   return ok(value)
|
|   // Writes a signed 64-bit integer (i64) over 8 bytes at offset, little-endian. An error if they do not fit: the buffer does not grow
|   [result<void>]writeI64LE(i32: offset, i64: value)
|   |   u64 raw = value->u64
|   |   return self.writeU64LE(offset, raw)
|
|   // Adds a signed 64-bit integer (i64) to the end as 8 little-endian bytes
|   [void]appendI64LE(i64: value)
|   |   u64 raw = value->u64
|   |   self.appendU64LE(raw)
|
|   // Reads a 32-bit floating point number (float) from 4 little-endian bytes at offset. An error if they do not fit in the buffer
|   [result<float>]readF32LE(i32: offset) @pure
|   |   u32 raw = self.readU32LE(offset)?
|   |   return ok(ms_f32_from_bits(raw))
|
|   // Writes a 32-bit floating point number (float) over 4 bytes at offset, little-endian. An error if they do not fit: the buffer does not
|   // grow
|   [result<void>]writeF32LE(i32: offset, float: value)
|   |   return self.writeU32LE(offset, ms_f32_bits(value))
|
|   // Adds a 32-bit floating point number (float) to the end as 4 little-endian bytes
|   [void]appendF32LE(float: value)
|   |   self.appendU32LE(ms_f32_bits(value))
|
|   // Reads a 64-bit floating point number (f64) from 8 little-endian bytes at offset. An error if they do not fit in the buffer
|   [result<f64>]readF64LE(i32: offset) @pure
|   |   u64 raw = self.readU64LE(offset)?
|   |   return ok(ms_f64_from_bits(raw))
|
|   // Writes a 64-bit floating point number (f64) over 8 bytes at offset, little-endian. An error if they do not fit: the buffer does not
|   // grow
|   [result<void>]writeF64LE(i32: offset, f64: value)
|   |   return self.writeU64LE(offset, ms_f64_bits(value))
|
|   // Adds a 64-bit floating point number (f64) to the end as 8 little-endian bytes
|   [void]appendF64LE(f64: value)
|   |   self.appendU64LE(ms_f64_bits(value))
