#pragma once

// Интерактивная сессия: `ms` без файла в терминале
int runRepl();

// Служебный режим для REPL на Windows, см. repl.cpp
int replCompileMain(int argc, char* argv[]);
