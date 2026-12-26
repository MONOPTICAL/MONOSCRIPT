#pragma once
#include <string>
#include <vector>

// Команды проекта: new, init, check, build, clean, а также run и test без файла.
// Возвращает true, если команда уже выполнена, код выхода тогда в exitCode.
// Иначе args может быть переписан в обычный вызов с файлом: ms build -> ms --compile build/app src/main.ms
bool projectCommand(std::vector<std::string>& args, int& exitCode);
