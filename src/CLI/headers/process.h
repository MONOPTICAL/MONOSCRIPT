#pragma once
#include <string>
#include <vector>

// Запуск программы без shell: на Windows его нет в привычном виде, а кавычки у sh и cmd разные.
struct ProcessResult
{
    int exitCode = -1;  // -1: не запустилась; 124: не уложилась в таймаут (как у timeout); 128+N: убита сигналом N (как в sh)
    std::string output; // stdout и stderr вместе, как с 2>&1
};

// argv[0] ищется в PATH. stdin наследуется. cwd пустой - текущая папка
ProcessResult runProcess(const std::vector<std::string>& argv, const std::string& cwd, int timeoutSeconds);

int currentProcessId();
