// Case and normalization by the Unicode tables of utf8proc. third_party/README.md tells how to update them.
// Broken bytes of a text become U+FFFD. Offsets of the old text do not fit the new one: its length changes
use mono.text.utf8

// Letter case and normalization for all languages. Broken bytes of a text become U+FFFD
[namespace]unicode
|   // The version of the tables, such as "18.0.0"
|   [string]version() @pure
|   |   return ms_unicode_version()
|
|   // Each character turns into exactly one, whatever the language and the neighbours: upper("ß") is "ẞ", not "SS".
|   // To compare texts without case use fold
|   [string]lower(string: text)
|   |   return ms_unicode_map(utf8.repair(text), 0)
|
|   // The upper case of every character. Each one turns into exactly one, as in lower
|   [string]upper(string: text)
|   |   return ms_unicode_map(utf8.repair(text), 1)
|
|   // A form for comparison without case: "Straße" and "STRASSE" give the same. Not for showing
|   [string]fold(string: text)
|   |   return ms_unicode_map(utf8.repair(text), 2)
|
|   // The same characters can be written with different bytes: "é" is one code point or "e" with an accent after it.
|   // nfc joins them and nfd takes them apart. Normalize both texts before comparing them
|   [string]nfc(string: text)
|   |   return ms_unicode_map(utf8.repair(text), 3)
|
|   // Takes characters apart into a base and its accents, the opposite of nfc
|   [string]nfd(string: text)
|   |   return ms_unicode_map(utf8.repair(text), 4)
|
|   // The K forms also lose differences in look: "ﬁ" becomes "fi" and "²" becomes "2"
|   [string]nfkc(string: text)
|   |   return ms_unicode_map(utf8.repair(text), 5)
|
|   // nfd that also loses differences in look, as nfkc does
|   [string]nfkd(string: text)
|   |   return ms_unicode_map(utf8.repair(text), 6)
|
|   // Equal without regard to case and to the way accents are written
|   [i1]same(string: a, string: b)
|   |   return nfd(fold(nfd(a))) == nfd(fold(nfd(b)))
