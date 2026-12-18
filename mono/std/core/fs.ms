// Вне namespace короткое имя вызывает нативную функцию без рекурсии.
[result<string>]ms_fs_readFile(string: path) @private
|   return readFile(path)

[result<void>]ms_fs_writeFile(string: path, string: text) @private
|   return writeFile(path, text)

[result<void>]ms_fs_appendFile(string: path, string: text) @private
|   return appendFile(path, text)

[namespace]fs
|   [result<string>]readFile(string: path)
|   |   return ms_fs_readFile(path)
|
|   [result<void>]writeFile(string: path, string: text)
|   |   return ms_fs_writeFile(path, text)
|
|   [result<void>]appendFile(string: path, string: text)
|   |   return ms_fs_appendFile(path, text)
