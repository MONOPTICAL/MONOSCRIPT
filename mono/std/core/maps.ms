use 
|> arrays
|> collections

[namespace]maps
|   // Функция получения всех ключей карты
|   [array<T>]keys<T, Q>(map<T, Q>: m) @pure
|   |   array<T> result = []
|   |   for k in m
|   |   |   push(result, k)
|   |   return result
|   
|   // Функция получения всех значений карты
|   [array<Q>]values<T, Q>(map<T, Q>: m) @pure
|   |   array<Q> result = []
|   |   for k in m
|   |   |   push(result, m[k])
|   |   return result
|   
|   // Функция очистки карты
|   [void]clear<T, Q>(map<T, Q>: m)
|   |   for k in keys(m)
|   |   |   del(m, k) 
|   
|   // Функция получения значения по ключу с возможностью указания значения по умолчанию
|   [Q]getOr<T,Q>(map<T, Q>: m, T: key, Q: defaultValue) @pure
|   |   if has(m, key)
|   |   |   return m[key]
|   |   return defaultValue
|   
|   // Функция получения значения по ключу с вставкой значения по умолчанию, если ключ отсутствует
|   [Q]getOrInsert<T, Q>(map<T, Q>: m, T: key, Q: defaultValue)
|   |   if has(m, key)
|   |   |   return m[key]  
|   |   m[key] = defaultValue
|   |   return defaultValue
|   
|   // Функция обхода всех элементов карты с применением заданной функции
|   [void]forEach<T, Q>(map<T, Q>: m, func: f(T: key, Q: value)->void)
|   |   for k in m
|   |   |   f(k, m[k])
|   
|   // Функция получения всех пар ключ-значение карты
|   [array<pair<T, Q>>]entries<T, Q>(map<T, Q>: m)
|   |   array<pair<T, Q>> result = []
|   |   for k in m
|   |   |   pair<T, Q> p = pair(k, m[k])
|   |   |   push(result, p)
|   |   return result
|   
|   // Функция создания копии карты
|   [map<T, Q>]copy<T, Q>(map<T, Q>: m) @pure
|   |   map<T, Q> result = {}
|   |   for k in m
|   |   |   result[k] = m[k]
|   |   return result
|   
|   // Новый map из a и b; при одинаковом ключе берётся значение из b. a и b не меняются
|   [map<T, Q>]merge<T, Q>(map<T, Q>: a, map<T, Q>: b) @pure
|   |   map<T, Q> result = {}
|   |   for k in a
|   |   |   result[k] = a[k]
|   |   for k in b
|   |   |   result[k] = b[k]
|   |   return result
|   
|   // Новый map из пар, для которых f вернула true
|   [map<T, Q>]filter<T, Q>(map<T, Q>: m, func: f(T: key, Q: value) -> i1)
|   |   map<T, Q> result = {}
|   |   for k in m
|   |   |   if f(k, m[k])
|   |   |   |   result[k] = m[k]
|   |   return result
|   
|   // Новый map с теми же ключами и значениями f(value)
|   [map<T, R>]mapValues<T, Q, R>(map<T, Q>: m, func: f(Q: value) -> R)
|   |   map<T, R> result = {}
|   |   for k in m
|   |   |   result[k] = f(m[k])
|   |   return result
|
|   // Ключи по возрастанию, O(n log n). Сам map держит порядок вставки
|   [array<T>]sortedKeys<T, Q>(map<T, Q>: m)
|   |   array<T> result = keys(m)
|   |   arrays.sort(result)
|   |   return result
|
|   // Свёртка по парам в порядке вставки, O(n)
|   [A]fold<T, Q, A>(map<T, Q>: m, A: start, func: f(A: acc, T: key, Q: value) -> A)
|   |   A acc = start
|   |   for k in m
|   |   |   acc = f(acc, k, m[k])
|   |   return acc
