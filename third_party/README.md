# Vendored libraries

The files here are unchanged copies. `CMakeLists.txt` compiles them into the runtime library with hidden names, so a program can link its own copy of the same library.

| Library | Version | Used by | License | Archive |
| --- | --- | --- | --- | --- |
| llhttp | 9.5.0 | `mono.net.httpserver` | MIT | <https://github.com/nodejs/llhttp/archive/refs/tags/release/v9.5.0.tar.gz> |
| utf8proc | 2.12.0, Unicode 18.0.0 | `mono.text.unicode` | MIT | <https://github.com/JuliaStrings/utf8proc/archive/refs/tags/v2.12.0.tar.gz>, SHA-256 `f564011d38b2888d583d510b08e69ffa15aa117155db1b9b49ef1dfe1fa25111` |

## Update the Unicode tables

Unicode has a new version every year, and utf8proc makes a release for it. The tables are in `utf8proc_data.c`. Do not edit or generate them here.

1. Download the archive of the new utf8proc release.
2. Copy `utf8proc.c`, `utf8proc_data.c`, `utf8proc.h` and `LICENSE.md` over the files in `third_party/utf8proc`.
3. Change the version and the SHA-256 in the table above and the version in the comment in `CMakeLists.txt`.
4. Change the expected `unicode.version()` in `tests/frontend/lib/text_utf8.ms`.
5. Build and run `ctest --test-dir build -R 'text-data|frontend'`. `text-data` compares case and normalization of every character that Python knows with Python's own tables.

A new version adds characters. It does not change the normalization of the old ones, so stored normalized text stays valid. An old letter can get an upper case or lower case pair.

## Update llhttp

Copy `src/api.c`, `src/http.c`, `src/llhttp.c`, `include/llhttp.h` and the license from the release archive. `llhttp_sse42.c`, if the release has it, is not needed: it only makes some processors faster. Then run `ctest --test-dir build -R http-server`.
