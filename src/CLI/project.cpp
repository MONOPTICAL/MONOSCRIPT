#include "headers/project.h"
#include "headers/process.h"
#include "headers/ui.h"
#include "../loader/headers/loader.h"
#include "../loader/headers/project.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;
using Args = std::vector<std::string>;

// Лежит в build/, который создал ms build. По нему ms clean отличает свою папку от чужой
static const char* const BUILD_MARK = ".monoscript";

static void writeNew(const fs::path& path, const std::string& text) {
    if (fs::exists(path)) return; // чужой файл не трогаем
    std::ofstream file(path, std::ios::binary);
    file << text;
    file.close();
    if (!file) throw std::runtime_error("could not write " + path.string());
    std::cout << "  " << ui::style(stdout, ui::ACCENT) << "created" << ui::style(stdout, ui::RESET) << "  " << path.string() << "\n";
}

// Кладёт в папку манифест и пример. Папки, которые уже есть, не дополняет
static void createProject(const fs::path& folder) {
    if (fs::exists(folder / project::MANIFEST)) throw std::runtime_error((folder / project::MANIFEST).string() + " already exists");
    std::string name = fs::weakly_canonical(fs::absolute(folder)).filename().string();
    std::replace(name.begin(), name.end(), '-', '_');
    if (!project::validName(name))
        throw std::runtime_error("'" + name + "' cannot be a package name: use letters, digits and _, not a word of the language");

    const bool source = !fs::exists(folder / "src"), tests = !fs::exists(folder / "tests"), examples = !fs::exists(folder / "examples");
    fs::create_directories(folder / "src");
    writeNew(folder / project::MANIFEST,
        "[package]\nname = \"" + name + "\"\nversion = \"0.1.0\"\n\n[build]\nentry = \"src/main.ms\"\n");
    writeNew(folder / ".gitignore", "/build/\n");
    if (!source) return; // код уже есть: тест и пример к нему придумать не из чего
    writeNew(folder / "src" / "main.ms",
        "use greeting\n\n[i32]main()\n|   echo(greeting(\"" + name + "\"))\n|   return 0\n");
    writeNew(folder / "src" / "greeting.ms",
        "[string]greeting(string: name) @pure\n|   return \"Hello from \" + name\n");
    if (tests) {
        fs::create_directories(folder / "tests");
        writeNew(folder / "tests" / "greeting_test.ms",
            "use mono.tests, greeting\n\n[void]greets_by_name() @test\n|   assert_eq(greeting(\"you\"), \"Hello from you\")\n");
    }
    if (examples) {
        fs::create_directories(folder / "examples");
        writeNew(folder / "examples" / "hello.ms",
            "// ms run examples/hello.ms\nuse greeting\n\n[i32]main()\n|   echo(greeting(\"an example\"))\n|   return 0\n");
    }
}

static project::Package& openHere(const std::string& command) {
    const fs::path root = project::findRoot(fs::current_path());
    if (root.empty())
        throw std::runtime_error("ms " + command + ": no " + project::MANIFEST + " in this folder or above it. Create a project with ms init");
    return project::open(root);
}

// Путь для сообщений и запуска: от текущей папки, если получается
static std::string shown(const fs::path& path) {
    std::error_code ec;
    const auto relative = fs::relative(path, ec);
    return ec || relative.empty() ? path.string() : relative.string();
}

static std::string entryOf(const project::Package& package, bool library) {
    const fs::path entry = package.root / package.entry;
    if (fs::is_regular_file(entry)) return shown(entry);
    // У библиотеки main.ms нет, проверяем её главный модуль
    if (library)
        for (const auto& folder : package.paths)
            if (fs::is_regular_file(folder / (package.name + ".ms"))) return shown(folder / (package.name + ".ms"));
    throw std::runtime_error("no " + shown(entry) + ". Create it or set build.entry in " + project::MANIFEST);
}

static int testProject(const project::Package& package, const Args& flags) {
    std::set<fs::path> folders(package.paths.begin(), package.paths.end());
    folders.insert(package.root / "tests");
    std::set<fs::path> files;
    for (const auto& folder : folders) {
        if (!fs::is_directory(folder)) continue;
        for (const auto& entry : fs::recursive_directory_iterator(folder)) {
            if (!entry.is_regular_file() || entry.path().extension() != ".ms") continue;
            std::ifstream file(entry.path());
            std::stringstream text;
            text << file.rdbuf();
            if (text.str().find("@test") != std::string::npos) files.insert(entry.path());
        }
    }
    if (files.empty()) {
        std::cout << "No @test functions in the project\n";
        return 0;
    }

    // Каждый файл это отдельная программа со своими глобальными, поэтому и процесс у него свой
    int failed = 0;
    for (const auto& path : files) {
        const std::string name = path.lexically_relative(package.root).string();
        std::cout << ui::style(stdout, ui::BOLD) << name << ui::style(stdout, ui::RESET) << "\n" << std::flush;
        Args command = {loader::getExecutablePath(), "test"};
        command.insert(command.end(), flags.begin(), flags.end());
        command.push_back(name);
        const ProcessResult result = runProcess(command, package.root.string(), 600);
        std::cout << result.output << "\n";
        if (result.exitCode == 124) std::cout << "  stopped after 10 minutes\n";
        if (result.exitCode != 0) ++failed;
    }
    std::cout << files.size() - failed << " of " << files.size() << " test files passed" << std::endl;
    return failed ? 1 : 0;
}

static void cleanProject(const project::Package& package) {
    const fs::path build = package.root / "build";
    if (!fs::exists(fs::symlink_status(build))) {
        std::cout << "Nothing to clean\n";
        return;
    }
    if (!fs::is_directory(fs::symlink_status(build)) || !fs::exists(build / BUILD_MARK))
        throw std::runtime_error(shown(build) + " was not created by ms build, delete it yourself if it is not needed");
    fs::remove_all(build);
    std::cout << "Removed " << shown(build) << "\n";
}

bool projectCommand(Args& args, int& exitCode) {
    // Команда это первое слово, перед ней могут стоять флаги: ms --timings run
    size_t at = 0;
    while (at < args.size() && args[at].starts_with("-")) {
        if (args[at] == "--compile" || args[at] == "--run_tests" || args[at] == "--run" || args[at] == "--help" || args[at] == "--version") return false;
        at += args[at] == "--target" ? 2 : 1;
    }
    if (at >= args.size()) return false;
    const std::string command = args[at];
    static const std::set<std::string> known = {"new", "init", "check", "build", "clean", "run", "test"};
    if (!known.contains(command)) return false;

    // Флаги компилятора и то, что после них: файл или аргументы программы за --
    Args flags(args.begin(), args.begin() + at), rest;
    bool separated = false;
    for (size_t i = at + 1; i < args.size(); ++i) {
        if (args[i] == "--") { separated = true; rest.assign(args.begin() + i + 1, args.end()); break; }
        if (!args[i].starts_with("-")) { rest.assign(args.begin() + i, args.end()); break; }
        if (args[i] == "--help") return false;
        flags.push_back(args[i]);
        if (args[i] == "--target" && i + 1 < args.size()) flags.push_back(args[++i]);
    }
    const auto nothingElse = [&](const std::string& usage) {
        if (!rest.empty() || separated) throw std::runtime_error("usage: " + usage);
    };
    exitCode = 0;

    if (command == "new") {
        if (rest.size() != 1 || separated || !flags.empty()) throw std::runtime_error("usage: ms new NAME");
        if (fs::exists(rest[0])) throw std::runtime_error(rest[0] + " already exists. To make a project of it: cd " + rest[0] + ", then ms init");
        createProject(rest[0]);
        std::cout << "\n  cd " << rest[0] << "\n  ms run\n";
        return true;
    }
    if (command == "init") {
        nothingElse("ms init");
        if (!flags.empty()) throw std::runtime_error("usage: ms init");
        createProject(fs::current_path());
        return true;
    }
    if (command == "clean") {
        nothingElse("ms clean");
        cleanProject(openHere(command));
        return true;
    }

    // С файлом всё как без проекта: ms run app.ms, ms test app.ms, ms check app.ms
    if (!rest.empty() && !separated) {
        if (command == "build") throw std::runtime_error("ms build builds the project and takes no file. For one file: ms --compile OUT " + rest[0]);
        if (command == "check") {
            if (rest.size() != 1) throw std::runtime_error("usage: ms check [FILE]");
            args = flags;
            args.push_back(rest[0]);
        }
        return false;
    }
    if (command == "run") {
        if (project::findRoot(fs::current_path()).empty() && !separated) return false; // REPL или программа из stdin
        const auto& package = openHere(command);
        args = flags;
        args.push_back("run");
        args.push_back(entryOf(package, false));
        args.insert(args.end(), rest.begin(), rest.end());
        return false;
    }
    nothingElse("ms " + command);
    const auto& package = openHere(command);
    if (command == "test") {
        exitCode = testProject(package, flags);
        return true;
    }
    args = flags;
    if (command == "build") {
        const std::string entry = entryOf(package, false);
        const fs::path build = package.root / "build";
        if (fs::create_directories(build)) std::ofstream(build / BUILD_MARK) << "Created by ms build, removed by ms clean\n";
        args.push_back("--compile");
        args.push_back(shown(build / package.output));
        args.push_back(entry);
    }
    else args.push_back(entryOf(package, true));
    return false;
}
