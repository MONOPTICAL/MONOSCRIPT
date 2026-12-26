#include "headers/process.h"
#include <chrono>

#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <process.h>
#include <thread>

static std::wstring widen(const std::string& text)
{
    if (text.empty()) return L"";
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}

// Правила разбора командной строки CRT (CommandLineToArgvW): обратные косые перед кавычкой удваиваются
static void appendQuoted(std::wstring& line, const std::wstring& argument)
{
    if (!argument.empty() && argument.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
        line += argument;
        return;
    }
    line += L'"';
    for (size_t i = 0; ; ++i) {
        size_t backslashes = 0;
        while (i < argument.size() && argument[i] == L'\\') { ++i; ++backslashes; }
        if (i == argument.size()) {
            line.append(backslashes * 2, L'\\');
            break;
        }
        if (argument[i] == L'"') line.append(backslashes * 2 + 1, L'\\');
        else line.append(backslashes, L'\\');
        line += argument[i];
    }
    line += L'"';
}

ProcessResult runProcess(const std::vector<std::string>& argv, const std::string& cwd, int timeoutSeconds)
{
    ProcessResult result;
    if (argv.empty()) return result;

    SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE readEnd = nullptr, writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, &inherit, 0)) return result;
    SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0); // иначе ребёнок держит свой же канал и EOF не наступит

    std::wstring commandLine;
    for (size_t i = 0; i < argv.size(); ++i) {
        if (i) commandLine += L' ';
        appendQuoted(commandLine, widen(argv[i]));
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = writeEnd;
    startup.hStdError = writeEnd;
    PROCESS_INFORMATION process{};
    const std::wstring directory = widen(cwd);
    const BOOL started = CreateProcessW(nullptr, commandLine.data(), nullptr, nullptr, TRUE, 0, nullptr,
                                        directory.empty() ? nullptr : directory.c_str(), &startup, &process);
    CloseHandle(writeEnd);
    if (!started) {
        CloseHandle(readEnd);
        return result;
    }

    // ReadFile блокирует, поэтому читаем в отдельном потоке, а здесь ждём процесс с таймаутом
    std::thread reader([&] {
        char buffer[4096];
        DWORD count = 0;
        while (ReadFile(readEnd, buffer, sizeof(buffer), &count, nullptr) && count > 0)
            result.output.append(buffer, count);
    });

    const bool timedOut = WaitForSingleObject(process.hProcess, static_cast<DWORD>(timeoutSeconds) * 1000) == WAIT_TIMEOUT;
    if (timedOut) {
        TerminateProcess(process.hProcess, 124);
        WaitForSingleObject(process.hProcess, INFINITE);
    }
    reader.join();

    DWORD code = 0;
    GetExitCodeProcess(process.hProcess, &code);
    result.exitCode = timedOut ? 124 : static_cast<int>(code);
    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);
    CloseHandle(readEnd);
    return result;
}

int currentProcessId() { return _getpid(); }

void pinLibrary(void* handle)
{
    HMODULE module = nullptr;
    if (handle)
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                           static_cast<LPCWSTR>(handle), &module);
}

#else

#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <sys/wait.h>
#include <unistd.h>

ProcessResult runProcess(const std::vector<std::string>& argv, const std::string& cwd, int timeoutSeconds)
{
    ProcessResult result;
    if (argv.empty()) return result;

    int channel[2];
    if (pipe(channel) != 0) return result;

    std::vector<char*> args;
    for (const auto& argument : argv) args.push_back(const_cast<char*>(argument.c_str()));
    args.push_back(nullptr);

    const pid_t pid = fork();
    if (pid < 0) {
        close(channel[0]);
        close(channel[1]);
        return result;
    }
    if (pid == 0) {
        close(channel[0]);
        dup2(channel[1], STDOUT_FILENO);
        dup2(channel[1], STDERR_FILENO);
        close(channel[1]);
        if (!cwd.empty() && chdir(cwd.c_str()) != 0) _exit(127);
        execvp(args[0], args.data()); // без #! execvp сам отдаёт файл в /bin/sh, как раньше popen
        _exit(127);
    }
    close(channel[1]);

    using clock = std::chrono::steady_clock;
    const auto deadline = clock::now() + std::chrono::seconds(timeoutSeconds);
    bool timedOut = false;
    char buffer[4096];
    for (;;) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - clock::now()).count();
        if (left <= 0) { timedOut = true; break; }
        pollfd ready{channel[0], POLLIN, 0};
        const int polled = poll(&ready, 1, static_cast<int>(left));
        if (polled < 0 && errno == EINTR) continue;
        if (polled <= 0) { timedOut = polled == 0; break; }
        const ssize_t count = read(channel[0], buffer, sizeof(buffer));
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) break; // EOF: программа закрыла вывод
        result.output.append(buffer, static_cast<size_t>(count));
    }
    // timeout посылал SIGTERM: программа, которая его ловит, могла бы не выйти, поэтому сразу SIGKILL
    if (timedOut) kill(pid, SIGKILL);
    close(channel[0]);

    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    if (timedOut) result.exitCode = 124;
    else if (WIFEXITED(status)) result.exitCode = WEXITSTATUS(status);
    else if (WIFSIGNALED(status)) result.exitCode = 128 + WTERMSIG(status);
    return result;
}

int currentProcessId() { return static_cast<int>(getpid()); }

#endif
