// Чисто лексические операции. Единственный платформенный параметр — тип разделителей.
[string]ms_path_separator(i1: list) @private @pure
|   if ms_fs_windows()
|   |   if list: return ";"
|   |   return "\\"
|   if list: return ":"
|   return "/"

// Paths as text, by the rules of the current system. Nothing here touches the disk
[namespace]path
|   const string SEPARATOR = ms_path_separator(false)
|   const string PATH_SEPARATOR = ms_path_separator(true)
|
|   [i1]sep(char: c) @private @pure
|   |   return c == '/' or (ms_fs_windows() and c == '\\')
|
|   [i1]drive(string: s) @private @pure
|   |   if !ms_fs_windows() or len(s) < 2: return false
|   |   char c = s[0]
|   |   return s[1] == ':' and ((c >= 'A' and c <= 'Z') or (c >= 'a' and c <= 'z'))
|
|   // Диск или UNC-ресурс. При обработке .. за корень ресурса не выходим.
|   [string]volume(string: s) @private @pure
|   |   if drive(s): return substr(s, 0, 2)
|   |   if !ms_fs_windows() or len(s) < 3: return ""
|   |   if !sep(s[0]) or !sep(s[1]) or sep(s[2]): return ""
|   |   i32 i = 2
|   |   while i < len(s) and !sep(s[i])
|   |   |   i += 1
|   |   if i == len(s): return ""
|   |   i32 j = i + 1
|   |   while j < len(s) and !sep(s[j])
|   |   |   j += 1
|   |   if j == i + 1: return ""
|   |   return "\\\\" + substr(s, 2, i - 2) + "\\" + substr(s, i + 1, j - i - 1)
|
|   // Whether the path starts from the root: "/a" on Linux, "C:\a" or a network path on Windows
|   [i1]isAbsolute(string: s) @pure
|   |   i32 n = len(volume(s))
|   |   if ms_fs_windows() and n == 0: return false
|   |   return n > 2 or (n < len(s) and sep(s[n]))
|
|   // Whether the path depends on the current directory
|   [i1]isRelative(string: s) @pure
|   |   return !isAbsolute(s)
|
|   // The names of the path without separators and the drive: "/a//b/" gives "a" and "b"
|   [array<string>]split(string: s) @pure
|   |   array<string> parts = []
|   |   i32 i = len(volume(s))
|   |   while i < len(s)
|   |   |   if sep(s[i])
|   |   |   |   i += 1
|   |   |   |   continue
|   |   |   i32 start = i
|   |   |   while i < len(s) and !sep(s[i])
|   |   |   |   i += 1
|   |   |   if len(parts) < 2147483647: push(parts, substr(s, start, i - start))
|   |   return parts
|
|   // Joins two paths with one separator. If b starts from the root, a is dropped
|   [string]join(string: a, string: b) @pure
|   |   if len(b) == 0: return a
|   |   if len(a) == 0 or len(volume(b)) > 0: return b
|   |   if sep(b[0]): return volume(a) + b
|   |   if sep(a[len(a) - 1]) or (len(a) == 2 and drive(a)): return a + b
|   |   return a + path.SEPARATOR + b
|
|   // Joins all parts from left to right, as join of two paths does
|   [string]join(array<string>: parts) @pure
|   |   string s = ""
|   |   for part in parts
|   |   |   s = join(s, part)
|   |   return s
|
|   // Removes ".", extra separators and the pairs "name/..". An empty path gives ".". Links are not followed
|   [string]normalize(string: s) @pure
|   |   string root = volume(s)
|   |   i32 n = len(root)
|   |   i1 rooted = n > 2 or (n < len(s) and sep(s[n]))
|   |   if rooted: root += path.SEPARATOR
|   |   array<string> out = []
|   |   for part in split(s)
|   |   |   if part == ".": continue
|   |   |   if part == ".."
|   |   |   |   if len(out) > 0 and out[len(out) - 1] != ".."
|   |   |   |   |   pop(out)
|   |   |   |   |   continue
|   |   |   |   if rooted: continue
|   |   |   push(out, part)
|   |   if len(out) == 0 and !rooted: return root + "."
|   |   return root + join(out)
|
|   // The last name of the path: "/a/b/" gives "b". "" if there are no names
|   [string]basename(string: s) @pure
|   |   array<string> parts = split(s)
|   |   if len(parts) == 0: return ""
|   |   return parts[len(parts) - 1]
|
|   // The path without its last name: "/a/b/" gives "/a", "a" gives "."
|   [string]dirname(string: s) @pure
|   |   if len(s) == 0: return "."
|   |   i32 n = len(volume(s))
|   |   i32 i = len(s)
|   |   while i > n and sep(s[i - 1])
|   |   |   i -= 1
|   |   i1 rooted = n > 2 or (n < len(s) and sep(s[n]))
|   |   if i == n and rooted: return volume(s) + path.SEPARATOR
|   |   while i > n and !sep(s[i - 1])
|   |   |   i -= 1
|   |   while i > 0 and i - 1 > n and sep(s[i - 1])
|   |   |   i -= 1
|   |   if i == n and n <= 2: return volume(s) + "."
|   |   return substr(s, 0, i)
|
|   // The same as dirname
|   [string]parent(string: s) @pure
|   |   return dirname(s)
|
|   // The last extension with its point: "a.tar.gz" gives ".gz". "" for names without one, such as ".bashrc"
|   [string]extension(string: s) @pure
|   |   string name = basename(s)
|   |   if name == "..": return ""
|   |   i32 i = len(name) - 1
|   |   while i > 0
|   |   |   if name[i] == '.': return substr(name, i, len(name) - i)
|   |   |   i -= 1
|   |   return ""
|
|   // The last name without its extension: "x/a.tar.gz" gives "a.tar"
|   [string]stem(string: s) @pure
|   |   string name = basename(s)
|   |   return substr(name, 0, len(name) - len(extension(name)))
|
|   // Replaces the last extension, or adds one. ext works with a point or without, "" removes the extension
|   [string]changeExtension(string: s, string: ext) @pure
|   |   if len(s) == 0 or sep(s[len(s) - 1]): return s
|   |   string base = substr(s, 0, len(s) - len(extension(s)))
|   |   if len(ext) == 0 or ext[0] == '.': return base + ext
|   |   return base + "." + ext
|
|   // The path that leads from base to target: from "/a/b" to "/a/c" is "../c". The normalized target if there is no such path
|   [string]relative(string: base, string: target) @pure
|   |   string a = normalize(base)
|   |   string b = normalize(target)
|   |   if lower(volume(a)) != lower(volume(b)) or isAbsolute(a) != isAbsolute(b): return b
|   |   if a == b: return "."
|   |   array<string> left = split(a)
|   |   array<string> right = split(b)
|   |   if a == ".": return b
|   |   if b == ".": resize(right, 0)
|   |   i32 common = 0
|   |   while common < len(left) and common < len(right)
|   |   |   if left[common] != right[common]: break
|   |   |   common += 1
|   |   array<string> result = []
|   |   for i in range(common, len(left))
|   |   |   push(result, "..")
|   |   for i in range(common, len(right))
|   |   |   push(result, right[i])
|   |   return join(result)
