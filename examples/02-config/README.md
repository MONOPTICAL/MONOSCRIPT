# 02. Read a configuration file

Load a JSON configuration, report three expected errors and catch an out-of-bounds access.

## Run

Run in a directory where `config_example_tmp` does not exist. The example writes into that directory and removes it recursively on exit.

```bash
ms run main.ms
```

## Output

```text
no file: error 3, readFile: cannot open 'config_example_tmp/config.json': No such file or directory
broken json: error 1, json: line 1, column 12: unexpected end of input, expected ',' or '}'
bad port: error 100, port 99999 is out of range
good: example.org:8080
panic caught: index 7 out of bounds (len 2)
temporary files removed
```

## How it works

The program tries a missing file, malformed JSON, an invalid port and a valid configuration. The operating system supplies part of the first error message.

| Expression | Behavior |
|---|---|
| `json.parse(text)?` | Return the parse error to the caller. |
| `root.get("host")? else ...` | Use a default if the lookup fails. |
| `if loaded.ok` | Inspect success or report the error locally. |

The `attempt` block routes propagated errors to `else error` and runtime panics to `panic info`. Its `finally` block calls `fs.removeAll` on both paths. The example discards the cleanup result.

## Try it

Remove the `?` after `fs.mkdirAll(dir)` and check the file with `ms main.ms`. The compiler reports the unused result.

[All examples](../README.md) · [Source](main.ms) · [Error handling](../../LANGUAGE.md#errors-without-crashes) · [Files](../../LANGUAGE.md#files) · [JSON](../../LANGUAGE.md#json)
