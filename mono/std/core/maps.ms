use 
|> arrays
|> collections

// Functions for map. A map keeps its keys in the order they were added, and so do the results here
[namespace]maps
|   // All keys as a new array
|   [array<T>]keys<T, Q>(map<T, Q>: m) @pure
|   |   array<T> result = []
|   |   for k in m
|   |   |   push(result, k)
|   |   return result
|   
|   // All values as a new array, in the order of the keys
|   [array<Q>]values<T, Q>(map<T, Q>: m) @pure
|   |   array<Q> result = []
|   |   for k in m
|   |   |   push(result, m[k])
|   |   return result
|   
|   // Removes all entries
|   [void]clear<T, Q>(map<T, Q>: m)
|   |   for k in keys(m)
|   |   |   del(m, k) 
|   
|   // The value of the key, or defaultValue if there is no such key. The map does not change
|   [Q]getOr<T,Q>(map<T, Q>: m, T: key, Q: defaultValue) @pure
|   |   if has(m, key)
|   |   |   return m[key]
|   |   return defaultValue
|   
|   // The value of the key. If there is no such key, stores defaultValue under it and returns it
|   [Q]getOrInsert<T, Q>(map<T, Q>: m, T: key, Q: defaultValue)
|   |   if has(m, key)
|   |   |   return m[key]  
|   |   m[key] = defaultValue
|   |   return defaultValue
|   
|   // Calls f(key, value) for every entry
|   [void]forEach<T, Q>(map<T, Q>: m, func: f(T: key, Q: value)->void)
|   |   for k in m
|   |   |   f(k, m[k])
|   
|   // All entries as an array of pairs: first is the key, second is the value
|   [array<pair<T, Q>>]entries<T, Q>(map<T, Q>: m)
|   |   array<pair<T, Q>> result = []
|   |   for k in m
|   |   |   pair<T, Q> p = pair(k, m[k])
|   |   |   push(result, p)
|   |   return result
|   
|   // A new map with the same entries. Values of reference types are shared with the original
|   [map<T, Q>]copy<T, Q>(map<T, Q>: m) @pure
|   |   map<T, Q> result = {}
|   |   for k in m
|   |   |   result[k] = m[k]
|   |   return result
|   
|   // A new map with the entries of a and b. For a key in both the value comes from b. a and b do not change
|   [map<T, Q>]merge<T, Q>(map<T, Q>: a, map<T, Q>: b) @pure
|   |   map<T, Q> result = {}
|   |   for k in a
|   |   |   result[k] = a[k]
|   |   for k in b
|   |   |   result[k] = b[k]
|   |   return result
|   
|   // A new map with the entries for which f returned true
|   [map<T, Q>]filter<T, Q>(map<T, Q>: m, func: f(T: key, Q: value) -> i1)
|   |   map<T, Q> result = {}
|   |   for k in m
|   |   |   if f(k, m[k])
|   |   |   |   result[k] = m[k]
|   |   return result
|   
|   // A new map with the same keys and the values f(value)
|   [map<T, R>]mapValues<T, Q, R>(map<T, Q>: m, func: f(Q: value) -> R)
|   |   map<T, R> result = {}
|   |   for k in m
|   |   |   result[k] = f(m[k])
|   |   return result
|
|   // The keys in ascending order. O(n log n), the map itself does not change
|   [array<T>]sortedKeys<T, Q>(map<T, Q>: m)
|   |   array<T> result = keys(m)
|   |   arrays.sort(result)
|   |   return result
|
|   // Combines all entries, starting from start: acc = f(acc, key, value). O(n)
|   [A]fold<T, Q, A>(map<T, Q>: m, A: start, func: f(A: acc, T: key, Q: value) -> A)
|   |   A acc = start
|   |   for k in m
|   |   |   acc = f(acc, k, m[k])
|   |   return acc
