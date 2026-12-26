#include "headers/project.h"
#include "../includes/toml.hpp"
#include "../lexer/headers/Lexer.h"
#include "../parser/headers/EffectNames.h"
#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace fs = std::filesystem;

namespace project {

static std::map<fs::path, std::unique_ptr<Package>> packages; // папка -> пакет: один и тот же не читаем дважды
static Package* rootPackage = nullptr;

static bool inside(const fs::path& file, const fs::path& folder) {
    const auto relative = file.lexically_relative(folder);
    return !relative.empty() && *relative.begin() != "..";
}

fs::path findRoot(fs::path start) {
    std::error_code ec;
    start = fs::weakly_canonical(fs::absolute(start, ec), ec);
    for (;; start = start.parent_path()) {
        if (fs::is_regular_file(start / MANIFEST, ec)) return start;
        if (start == start.parent_path()) return {};
    }
}

// Имя пакета это ещё и namespace, под которым его видят другие: оно должно быть обычным именем языка
bool validName(const std::string& name) {
    if (name.empty() || name == "mono" || std::isdigit(static_cast<unsigned char>(name[0]))) return false;
    if (!std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::isalnum(c) || c == '_'; })) return false;
    Lexer lexer(name);
    lexer.tokenize();
    const auto& tokens = lexer.getTokens();
    return tokens.size() == 1 && tokens[0].size() == 1 && tokens[0][0].type == TokenType::Identifier;
}

// Опечатка в ключе молча ничего бы не делала
static void onlyKeys(const std::string& file, const std::string& where, const toml::value& table, const std::set<std::string>& known) {
    if (!table.is_table()) throw std::runtime_error(file + ": " + where + " must be a table");
    for (const auto& [key, value] : table.as_table())
        if (!known.contains(key)) {
            std::string list;
            for (const auto& name : known) list += (list.empty() ? "" : ", ") + name;
            throw std::runtime_error(file + ": unknown key '" + key + "' in " + where + ", known keys: " + list);
        }
}

static std::string text(const std::string& file, const std::string& where, const toml::value& table, const std::string& key, const std::string& otherwise) {
    if (!table.contains(key)) return otherwise;
    const auto& value = table.at(key);
    if (!value.is_string()) throw std::runtime_error(file + ": " + where + "." + key + " must be a string");
    return value.as_string();
}

static std::vector<std::string> list(const std::string& file, const std::string& where, const toml::value& value) {
    std::vector<std::string> result;
    if (!value.is_array()) throw std::runtime_error(file + ": " + where + " must be an array of strings");
    for (const auto& item : value.as_array()) {
        if (!item.is_string()) throw std::runtime_error(file + ": " + where + " must be an array of strings");
        result.push_back(item.as_string());
    }
    return result;
}

static fs::path insideRoot(const std::string& file, const std::string& where, const fs::path& root, const std::string& path) {
    const fs::path full = fs::weakly_canonical(root / path);
    if (path.empty() || fs::path(path).is_absolute() || !inside(full, root))
        throw std::runtime_error(file + ": " + where + " '" + path + "' must be a path inside the project");
    return full;
}

// ["fs.read", "net.*"] -> полный список
static std::set<std::string> effects(const std::string& file, const std::string& where, const toml::value& value) {
    std::set<std::string> result;
    for (const auto& name : list(file, where, value)) {
        const size_t before = result.size();
        if (effectNames.contains(name)) result.insert(name);
        else if (name.ends_with(".*"))
            for (const auto& effect : effectNames)
                if (effect.starts_with(name.substr(0, name.size() - 1))) result.insert(effect);
        if (result.size() == before && !effectNames.contains(name))
            throw std::runtime_error(file + ": " + where + ": unknown effect '" + name + "'");
    }
    return result;
}

static uint32_t mebibytes(const std::string& file, const std::string& where, const toml::value& value) {
    // 4096 МиБ: больше 32-битный wasm адресовать не может
    if (!value.is_integer() || value.as_integer() < 1 || value.as_integer() > 4096)
        throw std::runtime_error(file + ": " + where + " must be a whole number of MiB from 1 to 4096");
    return static_cast<uint32_t>(value.as_integer());
}

static bool dependsOn(const Package& package, const std::string& name) {
    for (const auto& [known, dependency] : package.dependencies)
        if (known == name || dependsOn(*dependency, name)) return true;
    return false;
}

// Зависимости к этому моменту уже прочитаны: по ним видно опечатку в имени пакета
static void readPlugins(const std::string& file, const toml::value& plugins, Package& package) {
    onlyKeys(file, "[plugins]", plugins, {"memory", "max_memory", "limits"});
    if (plugins.contains("memory")) package.pluginMemory = mebibytes(file, "plugins.memory", plugins.at("memory"));
    if (plugins.contains("max_memory")) package.maxPluginMemory = mebibytes(file, "plugins.max_memory", plugins.at("max_memory"));
    if (!plugins.contains("limits")) return;
    const auto& limits = plugins.at("limits");
    if (!limits.is_table()) throw std::runtime_error(file + ": [plugins.limits] must be a table");
    for (const auto& [name, value] : limits.as_table()) {
        const std::string where = "plugins.limits." + name;
        if (!value.is_table()) { // image = 128
            package.pluginLimits[name] = mebibytes(file, where, value);
            continue;
        }
        // utils.image = 128 для TOML это таблица utils с ключом image
        if (!dependsOn(package, name)) throw std::runtime_error(file + ": " + where + ": there is no dependency '" + name + "'");
        for (const auto& [plugin, limit] : value.as_table())
            package.dependencyLimits[name][plugin] = mebibytes(file, where + "." + plugin, limit);
    }
}

// opening: пакеты, которые читаются прямо сейчас. Встретили такой ещё раз, значит зависимости замкнулись
static Package& read(const fs::path& root, std::vector<fs::path>& opening) {
    const std::string file = (root / MANIFEST).string();
    if (std::find(opening.begin(), opening.end(), root) != opening.end())
        throw std::runtime_error(file + ": packages depend on each other in a circle");
    if (auto known = packages.find(root); known != packages.end()) return *known->second;
    if (!fs::is_regular_file(root / MANIFEST)) throw std::runtime_error("no " + MANIFEST + " in " + root.string());
    opening.push_back(root);

    toml::value data;
    try { data = toml::parse(file); }
    catch (const std::exception& e) { throw std::runtime_error(std::string(e.what())); }
    onlyKeys(file, "the manifest", data, {"package", "build", "dependencies", "plugins"});
    if (!data.contains("package")) throw std::runtime_error(file + ": no [package] table");

    auto package = std::make_unique<Package>();
    package->root = root;
    const auto& about = data.at("package");
    onlyKeys(file, "[package]", about, {"name", "version"});
    package->name = text(file, "package", about, "name", "");
    if (!validName(package->name))
        throw std::runtime_error(file + ": package.name '" + package->name + "' must be a plain name: letters, digits and _, not a word of the language");
    package->version = text(file, "package", about, "version", "0.1.0");

    package->entry = "src/main.ms";
    package->output = package->name;
    std::vector<std::string> folders = {"src"};
    if (data.contains("build")) {
        const auto& build = data.at("build");
        onlyKeys(file, "[build]", build, {"entry", "output", "paths"});
        package->entry = text(file, "build", build, "entry", package->entry);
        package->output = text(file, "build", build, "output", package->output);
        if (build.contains("paths")) folders = list(file, "build.paths", build.at("paths"));
    }
    insideRoot(file, "build.entry", root, package->entry);
    if (package->output.empty() || package->output == "." || package->output == ".." || package->output.find_first_of("/\\") != std::string::npos)
        throw std::runtime_error(file + ": build.output must be a file name without folders");
    for (const auto& folder : folders) package->paths.push_back(insideRoot(file, "build.paths", root, folder));

    if (data.contains("dependencies")) {
        const auto& dependencies = data.at("dependencies");
        if (!dependencies.is_table()) throw std::runtime_error(file + ": [dependencies] must be a table");
        for (const auto& [name, settings] : dependencies.as_table()) {
            const std::string where = "dependencies." + name;
            onlyKeys(file, where, settings, {"path", "effects"});
            const std::string path = text(file, where, settings, "path", "");
            if (path.empty()) throw std::runtime_error(file + ": " + where + " needs a path, for example " + name + " = { path = \"../" + name + "\" }");
            Package* found = nullptr;
            const fs::path folder = fs::weakly_canonical(root / path);
            if (!fs::is_regular_file(folder / MANIFEST))
                throw std::runtime_error(file + ": " + where + ": no " + MANIFEST + " in " + folder.string());
            found = &read(folder, opening);
            if (found->name != name)
                throw std::runtime_error(file + ": " + where + ": the package in " + folder.string() + " is named '" + found->name + "', use that name");
            found->dependency = true;
            package->dependencies[name] = found;
            package->grants[name] = settings.contains("effects") ? effects(file, where + ".effects", settings.at("effects")) : std::set<std::string>{};
        }
    }
    if (data.contains("plugins")) readPlugins(file, data.at("plugins"), *package);
    opening.pop_back();
    return *(packages[root] = std::move(package));
}

// Пакет не может разрешить своей зависимости больше, чем разрешили ему самому
static void spread(Package& parent, bool everything) {
    for (auto& [name, dependency] : parent.dependencies) {
        bool changed = false;
        for (const auto& effect : parent.grants.at(name))
            if (everything || parent.allowed.contains(effect)) changed |= dependency->allowed.insert(effect).second;
        if (changed) spread(*dependency, false);
    }
}

Package& open(const fs::path& root) {
    if (rootPackage && rootPackage->root == root) return *rootPackage;
    packages.clear();
    rootPackage = nullptr;
    std::vector<fs::path> opening;
    Package& package = read(fs::weakly_canonical(root), opening);

    // Имя пакета стоит перед всеми его именами, поэтому оно одно на программу
    std::map<std::string, fs::path> names;
    for (const auto& [folder, known] : packages)
        if (const auto [first, added] = names.emplace(known->name, folder); !added)
            throw std::runtime_error("two packages are named '" + known->name + "': " + first->second.string() + " and " + folder.string());
    spread(package, true);
    rootPackage = &package;
    return package;
}

void openFor(const std::string& sourceFile) {
    if (sourceFile.empty()) return;
    const fs::path root = findRoot(fs::absolute(sourceFile).parent_path());
    if (!root.empty()) open(root);
}

Package* current() { return rootPackage; }

Package* ownerOf(const fs::path& file) {
    if (!rootPackage) return nullptr;
    static std::map<std::string, Package*> known; // Спрашивают про одни и те же файлы много раз
    const auto [cached, added] = known.emplace(file.string(), nullptr);
    if (!added) return cached->second;
    const fs::path full = fs::weakly_canonical(file);
    // Зависимость может лежать внутри проекта (vendor/utils): берём самую глубокую папку
    for (const auto& [root, package] : packages)
        if (inside(full, root) && (!cached->second || inside(root, cached->second->root))) cached->second = package.get();
    return cached->second;
}

Package* dependencyOfModule(const std::string& module) {
    if (!rootPackage) return nullptr;
    const std::string name = module.substr(0, module.find('.'));
    for (const auto& [root, package] : packages)
        if (package->dependency && package->name == name) return package.get();
    return nullptr;
}

PluginMemory pluginMemory(const fs::path& wasm) {
    PluginMemory result;
    result.owner = ownerOf(wasm);
    if (!result.owner) return result;
    const std::string plugin = wasm.stem().string();

    const auto choose = [&](uint32_t mib, const Package* by) { result.mib = mib; result.setBy = by; };
    if (const auto own = result.owner->pluginLimits.find(plugin); own != result.owner->pluginLimits.end()) choose(own->second, result.owner);
    else if (result.owner->pluginMemory) choose(result.owner->pluginMemory, result.owner);

    // Чужой манифест главнее, и чем он ближе к программе, тем главнее. Поэтому идём от корня слоями.
    // Если в одном слое спорят двое, берём больше: иначе у одного из них плагину не хватит памяти
    std::set<const Package*> layer = {rootPackage}, seen;
    for (bool found = false; !layer.empty() && !found;) {
        std::set<const Package*> next;
        for (const Package* package : layer) {
            if (!seen.insert(package).second) continue;
            for (const auto& [name, dependency] : package->dependencies) next.insert(dependency);
            const auto limits = package->dependencyLimits.find(result.owner->name);
            if (limits == package->dependencyLimits.end()) continue;
            const auto limit = limits->second.find(plugin);
            if (limit == limits->second.end() || (found && limit->second <= result.mib)) continue;
            choose(limit->second, package);
            found = true;
        }
        layer = std::move(next);
    }

    if (rootPackage->maxPluginMemory && result.mib > rootPackage->maxPluginMemory) choose(rootPackage->maxPluginMemory, rootPackage);
    return result;
}

} // namespace project
