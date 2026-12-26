#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

// Проект: папка с monoscript.toml. Без него ms работает с отдельными файлами, как раньше.
namespace project {

inline const std::string MANIFEST = "monoscript.toml";

struct Package {
    std::string name, version;
    std::filesystem::path root;                          // папка с monoscript.toml, канонический путь
    std::string entry, output;                           // [build], entry относительно root
    std::vector<std::filesystem::path> paths;            // где use ищет модули, по умолчанию src
    std::map<std::string, Package*> dependencies;        // имя -> пакет
    std::map<std::string, std::set<std::string>> grants; // имя -> effects, которые ему разрешил этот пакет
    std::set<std::string> allowed;                       // что можно самому пакету с учётом всех, кто выше. Для корня не смотрим
    bool dependency = false;

    // [plugins], всё в МиБ. 0: не задано
    uint32_t pluginMemory = 0, maxPluginMemory = 0;
    std::map<std::string, uint32_t> pluginLimits;                                // свой плагин -> потолок
    std::map<std::string, std::map<std::string, uint32_t>> dependencyLimits;     // пакет -> его плагин -> потолок
};

// Ближайшая папка с monoscript.toml, начиная со start и вверх. Пустой путь: проекта нет
std::filesystem::path findRoot(std::filesystem::path start);

// Читает манифест и зависимости и делает проект текущим. Ошибки кидает std::runtime_error
Package& open(const std::filesystem::path& root);
void openFor(const std::string& sourceFile); // то же для проекта, в котором лежит файл, если он есть

bool validName(const std::string& name); // годится ли имя для пакета
Package* current(); // корневой пакет или nullptr
Package* ownerOf(const std::filesystem::path& file); // пакет, которому принадлежит файл, или nullptr
Package* dependencyOfModule(const std::string& module); // utils и utils.text -> пакет utils, для своих модулей nullptr

inline constexpr uint32_t DEFAULT_PLUGIN_MEMORY = 16; // МиБ, то же число, что MAX_MEMORY в monovm.h

struct PluginMemory {
    uint32_t mib = DEFAULT_PLUGIN_MEMORY;
    const Package* owner = nullptr; // чей плагин
    const Package* setBy = nullptr; // чей манифест назвал число. nullptr: никто, это значение по умолчанию
};
PluginMemory pluginMemory(const std::filesystem::path& wasm); // сколько памяти можно плагину за один вызов

} // namespace project
