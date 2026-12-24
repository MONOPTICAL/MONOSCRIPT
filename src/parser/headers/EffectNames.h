#pragma once
#include <set>
#include <string>

inline const std::set<std::string> effectNames = {
    "fs.read", "fs.write", "fs.delete", "net.read", "net.write", "net.listen", "net.connect",
    "proc.spawn", "proc.kill", "env.read", "env.write", "time.read", "random",
    "io.stdin", "io.stdout", "io.stderr", "mem.unsafe", "ffi", "state.read", "state.mutate",
    "thread.spawn", "sync",
    "unknown" // автор сам признаёт, что код может сделать что угодно: чужой extern, вызов неизвестной функции
};
