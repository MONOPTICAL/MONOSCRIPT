use mono.core.option

// The process and its environment
[namespace]os
|   // Command line arguments without the program name: both ./app a b and ms run app.ms a b give ["a", "b"]
|   [array<string>]args()
|   |   return ms_os_args()
|
|   // An environment variable. The option is empty if it is not set, and holds "" if it is set to an empty string.
|   // Error code 1: the name is empty or contains =, 2: the value cannot be read as UTF-8
|   [result<Option<string>>]env(string: name)
|   |   Option<string> found = Option()
|   |   result<string> value = ms_os_env(name)
|   |   if value.ok: found.value = value.value
|   |   else if value.code != 3: return err(value.code, value.error)
|   |   return ok(found)
