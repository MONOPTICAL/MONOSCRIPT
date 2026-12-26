#include "../CLI/headers/plugin.h"
#include "headers/Effects.h"
#include "../errors/headers/ErrorEngine.h"
#include "../loader/headers/project.h"
#include <functional>
#include <fstream>
#include <algorithm>
#include <deque>
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace {
using Set = std::set<std::string>;
bool label(const FunctionNode& f, const std::string& name) {
    return std::find(f.labels.begin(), f.labels.end(), name) != f.labels.end();
}

std::string join(const Set& names, bool json = false) {
    std::ostringstream out;
    for (auto& e : names) {
        if (out.tellp() > 0) out << ", ";
        auto name = e.starts_with('$') ? e.substr(1) : e;
        if (json) out << std::quoted(name);
        else out << name;
    }
    return out.str();
}

// Only runtime declarations pass through this table. A user function with
// the same spelling has a body and participates in the normal call graph.
Set primitive(const FunctionNode& f) {
    static const std::map<std::string, Set> builtins = {
        {"echo",{"io.stdout"}}, {"print",{"io.stdout"}}, {"eecho",{"io.stderr"}},
        {"input",{"io.stdin"}}, {"ms_os_args",{"env.read"}}, {"ms_os_env",{"env.read"}},
        {"ms_time_wall",{"time.read"}}, {"ms_time_monotonic",{"time.read"}}, {"ms_time_sleep",{"time.read"}},
        // Сервер: разбор готовых байт и общее состояние, сеть только через mono.net.socket
        {"ms_httpd_parser",{}}, {"ms_httpd_reset",{"state.mutate"}}, {"ms_httpd_feed",{"state.mutate"}},
        {"ms_httpd_state",{}}, {"ms_httpd_number",{}}, {"ms_httpd_method",{}}, {"ms_httpd_target",{}},
        {"ms_httpd_headers",{"state.mutate"}}, {"ms_httpd_take",{"state.mutate"}}, {"ms_gate_new",{}},
        {"ms_gate_listen",{"state.mutate"}}, {"ms_gate_listener",{}}, {"ms_gate_start",{"state.mutate"}},
        {"ms_gate_enter",{"state.mutate"}}, {"ms_gate_leave",{"state.mutate"}}, {"ms_gate_busy",{"state.mutate"}},
        {"ms_gate_stopping",{}}, {"ms_gate_stop",{"state.mutate"}}, {"ms_gate_next",{"state.mutate"}}, {"ms_gate_wait",{}},
        {"ms_gate_finish",{"state.mutate"}}, {"ms_gate_join",{}},
        // Запрос идёт внутри вызова, который чего-то ждёт, поэтому делать всё может любой из них
        {"ms_http_new",{}}, {"ms_http_start",{"net.connect","net.write","net.read"}},
        {"ms_http_status",{"net.connect","net.write","net.read"}}, {"ms_http_headers",{"state.mutate"}},
        {"ms_http_read",{"net.connect","net.write","net.read","state.mutate"}},
        {"ms_http_read_all",{"net.connect","net.write","net.read","state.mutate"}},
        {"ms_http_write",{"net.connect","net.write","net.read"}}, {"ms_http_close",{"state.mutate"}},
        {"readFile",{"fs.read"}}, {"writeFile",{"fs.write"}}, {"appendFile",{"fs.write"}},
        {"ms_fs_read_bytes",{"fs.read"}}, {"ms_fs_write_bytes",{"fs.write"}},
        {"ms_fs_stat",{"fs.read"}}, {"ms_fs_names",{"fs.read"}}, {"ms_fs_mkdir",{"fs.write"}},
        {"ms_fs_rmdir",{"fs.delete"}}, {"ms_fs_remove",{"fs.delete"}}, {"ms_fs_create",{"fs.write"}},
        {"ms_fs_copy",{"fs.read","fs.write"}}, {"ms_fs_rename",{"fs.write","fs.delete"}},
        {"ms_fs_remove_all",{"fs.delete"}},
        {"ms_bytes_resize",{"state.mutate"}}, {"ms_bytes_append",{"state.mutate"}},
        {"ms_bytes_write_uint",{"state.mutate"}}, {"ms_bytes_append_uint",{"state.mutate"}},
        {"ms_bytes_zeroed",{}}, {"ms_bytes_slice",{}}, {"ms_bytes_to_string",{}}, {"gc_collect",{}},
        {"ms_random_bytes",{"random"}}
    };
    // MonoVM ничего плагину не даёт. Всё, что он может, это поменять массив, который ему передали
    if (!f.pluginPath.empty()) return pluginChangesArguments(f) ? Set{"state.mutate"} : Set{};
    if (f.foreignLibrary.empty()) {
        auto it = builtins.find(f.name);
        if (it != builtins.end()) return it->second;
        // Новую функцию на D забыли описать: лучше unknown, чем молча посчитать её безобидной
        return label(f,"@pure") ? Set{} : Set{"unknown"};
    }
    // std верим, но она обязана сказать, что делает каждый её extern
    if (f.trusted) return f.effectsDeclared ? f.declaredEffects : label(f,"@pure") ? Set{} : Set{"unknown"};
    static const std::map<std::string, std::string> native = {
        {"connect","net.connect"}, {"getaddrinfo","net.connect"}, {"bind","net.listen"},
        {"listen","net.listen"}, {"accept","net.listen"}, {"recv","net.read"}, {"recvfrom","net.read"},
        {"send","net.write"}, {"sendto","net.write"}, {"shutdown","net.write"},
        {"getenv","env.read"}, {"setenv","env.write"}, {"unsetenv","env.write"},
        {"system","proc.spawn"}, {"fork","proc.spawn"}, {"kill","proc.kill"},
        {"time","time.read"}, {"clock_gettime","time.read"}, {"gettimeofday","time.read"},
        {"rand","random"}, {"getrandom","random"}
    };
    Set result = f.declaredEffects;
    result.insert("ffi");
    // Чужому объявлению не верим: код на C может сделать что угодно, что бы о нём ни написали.
    // @pure остаётся обещанием автора, его видно по ffi
    if (!label(f,"@pure")) result.insert("unknown");
    if (auto it = native.find(f.foreignSymbol); it != native.end()) result.insert(it->second);
    return result;
}
}

FunctionNode& EffectAnalysis::initializer(StructNode& record) {
    auto& f = defaults[&record];
    f.name = record.name + ".<defaults>";
    f.body = record.body;
    f.library = true;
    return f;
}

void EffectAnalysis::bind(const std::string& name, const std::shared_ptr<ASTNode>& value) {
    if (current) bindings[current][name] = resolve(value);
}

void EffectAnalysis::invalidate(const std::string& name) {
    if (current) reassigned[current].insert(name);
}

void EffectAnalysis::global(const std::shared_ptr<ASTNode>& declaration) {
    globals[declaration] = ++created;
}

void EffectAnalysis::touch(const std::shared_ptr<ASTNode>& declaration, const std::string& name) {
    if (current && globals.contains(declaration)) touched[current].emplace(declaration, name);
}

// Пока создаётся глобальная переменная, те, что объявлены ниже, ещё пустые: из её значения до них нельзя дойти и через функции
void EffectAnalysis::checkStartup() {
    std::set<Fn> kept; // Функции, которые при создании где-то запомнили: их могут позвать позже, через поле
    for (auto& start : graph[&startup]) {
        bool unclear = false; // Где-то по дороге зовут неизвестно какую функцию
        Fn asker = nullptr;   // и кто это делает
        std::map<Fn, Fn> cameFrom; // Кто позвал
        std::deque<Fn> work;
        auto follow = [&](Fn from, const Edge& edge) {
            auto target = edge.target.function;
            if (!target) {
                if (edge.direct.contains("unknown")) unclear = true, asker = from;
                return;
            }
            if (cameFrom.try_emplace(target, from).second) work.push_back(target);
            // Функцию из аргумента считаем вызванной, только если её там и правда зовут: Server(handler) её лишь запоминает
            for (auto& [i, arg] : edge.arguments)
                if (arg.function && (label(*target,"@pure") || target->inferredEffects.contains("$" + target->parameters[i].second))) {
                    if (cameFrom.try_emplace(arg.function, target).second) work.push_back(arg.function);
                } else if (arg.function) kept.insert(arg.function);
        };
        auto recall = [&] {
            if (work.empty() && unclear) for (auto known : kept)
                if (cameFrom.try_emplace(known, asker).second) work.push_back(known);
        };
        follow(nullptr, start);
        recall();
        while (!work.empty()) {
            auto fn = work.front();
            work.pop_front();
            for (auto& [declaration, name] : touched[fn]) {
                if (globals.at(declaration) <= start.created) continue;
                std::string trace = name;
                for (Fn step = fn; step; step = cameFrom.at(step))
                    trace = (step->associated.empty() ? shownName(step->name) : step->associated + "." + shownName(step->name)) + " -> " + trace;
                ErrorEngine::getInstance().reportWithHint(start.line, start.column, "",
                    "Global variable '" + name + "' is used before it is created",
                    trace + ". Globals are created from top to bottom, move '" + name + "' above this line");
            }
            for (auto& edge : graph[fn]) follow(fn, edge);
            recall();
        }
    }
}

EffectAnalysis::Scope EffectAnalysis::enterProgram() {
    startup.name = "<global initializers>";
    startup.body = std::make_shared<BlockNode>();
    startup.library = true;
    return enter(startup);
}

EffectAnalysis::Scope EffectAnalysis::enter(FunctionNode& fn) {
    auto previous = current;
    current = &fn;
    if (graph.try_emplace(current).second) order.push_back(current);
    if (!fn.foreignLibrary.empty()) fn.inferredEffects = primitive(fn);
    return {current, previous};
}

void EffectAnalysis::add(ASTNode& site, std::string effect) {
    if (!current) return;
    if (effect == "mem.unsafe" && current->trusted) return;
    // Initialize a fresh receiver without charging the caller for self.field.
    // Writes through nested references may still escape the constructor.
    if (effect == "state.mutate" && !current->associated.empty() &&
        (current->name == "init" || current->name.starts_with("init("))) {
        auto assignment = dynamic_cast<ReassignMemberNode*>(&site);
        auto root = assignment ? dynamic_cast<AccessExpression*>(assignment->accessExpression.get()) : nullptr;
        auto id = root ? dynamic_cast<IdentifierNode*>(root->expression.get()) : nullptr;
        auto field = root ? dynamic_cast<AccessExpression*>(root->nextAccess.get()) : nullptr;
        if (id && id->name == "self" && field && !field->nextAccess) return;
    }
    graph[current].push_back({site.line,site.column,{}, {}, {effect},effect,created});
}

EffectAnalysis::Target EffectAnalysis::named(const std::string& name) {
    if (auto known = bindings[current].find(name); known != bindings[current].end()) return known->second;
    for (auto& [type,parameter] : current->parameters)
        if (name == parameter && type->toString().starts_with("func<")) return {nullptr,name};
    if (auto lambda = captured.find(current); lambda != captured.end() && lambda->second.targets.contains(name))
        return {nullptr,name};
    return {};
}

// Звать до разбора тела лямбды
void EffectAnalysis::capture(FunctionNode& lambda) {
    if (!current) return;
    auto& from = captured[&lambda];
    from.creator = current;
    for (auto& [type,name] : lambda.captures)
        if (type->toString().starts_with("func<")) from.targets[name] = named(name);
}

EffectAnalysis::Target EffectAnalysis::resolve(const std::shared_ptr<ASTNode>& value) {
    if (auto lambda = std::dynamic_pointer_cast<LambdaNode>(value)) return {lambda->lifted.get(),{}};
    if (auto id = std::dynamic_pointer_cast<IdentifierNode>(value)) {
        if (id->referencedFunction) return {id->referencedFunction.get(),{}};
        return named(id->name);
    }
    return {};
}

namespace {
bool callbackTable(const std::shared_ptr<TypeNode>& type) {
    auto container = dynamic_cast<GenericTypeNode*>(type.get());
    if (!container || (container->baseName != "map" && container->baseName != "array") ||
        container->typeParameters.empty()) return false;
    auto element = dynamic_cast<GenericTypeNode*>(container->typeParameters.back().get());
    return element && element->baseName == "func";
}
}

void EffectAnalysis::tableRef(ASTNode& expression, const Node& declaration,
                              const std::shared_ptr<TypeNode>& type) {
    if (!callbackTable(type)) return;
    auto ref = expression.shared_from_this();
    origins[ref] = declaration;
    if (auto var = dynamic_cast<VariableAssignNode*>(declaration.get()); var && !var->expression)
        tables[declaration].opaque = true;
    // Field access uses the declaration in the struct. The type checker
    // creates a separate variable for the same declaration in its scope.
    if (dynamic_cast<VariableAssignNode*>(&expression)) {
        tables[ref].aliases.insert(declaration);
        tables[declaration].aliases.insert(ref);
    }
}

void EffectAnalysis::tableValue(Node declaration, const Node& value,
                                const std::shared_ptr<TypeNode>& type) {
    if (!callbackTable(type) || !current) return;
    if (!declaration) declaration = current->shared_from_this();
    if (origins.contains(declaration)) declaration = origins.at(declaration);
    auto& table = tables[declaration];
    if (auto items = std::dynamic_pointer_cast<BlockNode>(value)) {
        for (auto& item : items->statements) {
            auto pair = std::dynamic_pointer_cast<KeyValueNode>(item);
            tableWrite(declaration, pair ? pair->value : item);
        }
    } else if (auto empty = std::dynamic_pointer_cast<NoneNode>(value); empty && empty->isEmptyLiteral) {
        return;
    } else if (auto source = origins.find(value); source != origins.end()) {
        table.aliases.insert(source->second);
        tables[source->second].aliases.insert(declaration);
    } else {
        table.opaque = true;
    }
}

void EffectAnalysis::tableWrite(const Node& access, const Node& value) {
    Node key = origins.contains(access) ? origins.at(access) : access;
    if (!tables.contains(key) && key == access) return;
    auto& table = tables[key];
    if (auto lambda = std::dynamic_pointer_cast<LambdaNode>(value); lambda && lambda->lifted)
        table.targets.insert(lambda->lifted.get());
    else if (auto name = std::dynamic_pointer_cast<IdentifierNode>(value); name && name->referencedFunction)
        table.targets.insert(name->referencedFunction.get());
    else table.opaque = true;
}

void EffectAnalysis::connectTables() {
    Fn previous = current;
    const size_t total = created;
    for (auto& lookup : lookups) {
        current = lookup.caller;
        created = lookup.created;
        std::vector<Node> pending{lookup.table};
        std::set<Node> seen;
        std::set<Fn> targets;
        bool opaque = false;
        while (!pending.empty()) {
            Node key = pending.back();
            pending.pop_back();
            if (!seen.insert(key).second) continue;
            auto& table = tables[key];
            opaque |= table.opaque;
            targets.insert(table.targets.begin(), table.targets.end());
            pending.insert(pending.end(), table.aliases.begin(), table.aliases.end());
        }
        if (opaque || targets.empty()) add(*lookup.site, "unknown");
        for (Fn target : targets) call(*lookup.site, target, lookup.site->arguments);
    }
    current = previous;
    created = total;
}

void EffectAnalysis::indirect(CallNode& site, std::shared_ptr<ASTNode> value) {
    if (!current) return;
    if (value && value == site.calleeValue && origins.contains(value)) {
        lookups.push_back({current, origins.at(value), std::static_pointer_cast<CallNode>(site.shared_from_this()), created});
        return;
    }
    Target t = resolve(value);
    if (!value) t = named(site.callee);
    if (!t.function && t.parameter.empty()) return add(site,"unknown");
    if (t.function) return call(site,t.function,site.arguments);
    graph[current].push_back({site.line,site.column,t,{}, {},site.callee,created});
}

void EffectAnalysis::call(ASTNode& site, Fn fn, const std::vector<std::shared_ptr<ASTNode>>& args, size_t offset) {
    if (auto native = dynamic_cast<CallNode*>(&site); native && !fn->body) {
        auto effects = primitive(*fn);
        if ((!fn->foreignLibrary.empty() && fn->pluginPath.empty()) || effects.contains("state.mutate") || effects.contains("unknown"))
            native->changesArgument = true;
    }
    if (!current) return;
    if (callbackTable(fn->returnType)) tableRef(site, fn->shared_from_this(), fn->returnType);
    for (auto& arg : args)
        if (callbackTable(arg->inferredType) && origins.contains(arg))
            tables[origins.at(arg)].opaque = true;
    Edge edge{site.line,site.column,{fn,{}},{},{},fn->name,created};
    for (size_t i = offset; i < fn->parameters.size() && i-offset < args.size(); ++i)
        if (fn->parameters[i].first->toString().starts_with("func<"))
            edge.arguments[i] = resolve(args[i-offset]);
    graph[current].push_back(std::move(edge));
}

namespace {
// Only add missing labels. Never widen an explicit contract or edit an import.
void applyFixes(const std::string& path, const std::map<int,Set>& fixes) {
    if (fixes.empty()) return;
    namespace fs = std::filesystem;
    if (!fs::is_regular_file(path) || fs::is_symlink(path))
        throw std::runtime_error("--fix-effects requires a regular source file");
    std::ifstream input(path,std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open " + path);
    std::string source((std::istreambuf_iterator<char>(input)), {});
    input.close();
    size_t start = 0;
    int line = 1;
    for (auto& [number,names] : fixes) {
        while (line < number) {
            start = source.find('\n',start);
            if (start == std::string::npos) throw std::runtime_error("Cannot locate declaration");
            ++start;
            ++line;
        }
        auto end = source.find_first_of("\r\n", start);
        auto signature = source.substr(start,end-start);
        signature = signature.substr(0,signature.find("//"));
        auto pos = signature.rfind(')');
        if (pos == std::string::npos ||
            signature.find('[') == std::string::npos || signature.find("/*") != std::string::npos ||
            signature.find(':',pos) != std::string::npos)
            throw std::runtime_error("Cannot safely edit declaration on line " + std::to_string(number));
        source.insert(start+pos+1, " @effects(" + join(names) + ")");
    }
    fs::path tmp = path + ".effects.tmp";
    if (!fs::create_directory(tmp)) throw std::runtime_error("Temporary path already exists: " + tmp.string());
    auto file = tmp/"source";
    try {
        std::ofstream out(file,std::ios::binary);
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out << source;
        out.close();
        fs::permissions(file,fs::status(path).permissions());
        fs::rename(file,path);
    } catch (...) {
        fs::remove(file);
        fs::remove(tmp);
        throw;
    }
    fs::remove(tmp);
}
}

void EffectAnalysis::finish(const CLIOptions& options) {
    connectTables();
    auto& diagnostics = ErrorEngine::getInstance();
    // Symbolic $name effects are substituted at each call, including forwarding
    // a callback through another higher-order function.
    auto summary = [](Fn f) -> Set {
        if (!f->body) return primitive(*f);
        return f->effectsDeclared ? f->declaredEffects : f->inferredEffects;
    };
    std::function<Set(Fn, const Target&)> callback;
    auto fromCreator = [&](Fn caller, Fn lambda, const std::string& name) -> Set {
        auto from = captured.find(lambda);
        if (from == captured.end() || from->second.creator != caller || !from->second.targets.contains(name)) return {"unknown"};
        return callback(caller,from->second.targets.at(name));
    };
    callback = [&](Fn caller, const Target& target) -> Set {
        if (target.function) {
            Set result;
            for (auto& e : summary(target.function)) {
                if (e.starts_with('$')) result.merge(fromCreator(caller,target.function,e.substr(1)));
                else result.insert(e);
            }
            return result;
        }
        if (target.parameter.empty()) return {"unknown"};
        if (caller->callbackBounds.contains(target.parameter))
            return caller->callbackBounds.at(target.parameter);
        if (label(*caller,"@pure")) return {};
        return {"$"+target.parameter};
    };
    auto instantiate = [&](Fn caller, const Edge& edge) {
        if (!edge.target.parameter.empty()) return callback(caller,edge.target);
        Set result = edge.direct;
        auto target = edge.target.function;
        if (!target) return result;
        for (auto& e : summary(target)) {
            if (!e.starts_with('$')) {
                result.insert(e);
                continue;
            }
            Set bound = fromCreator(caller,target,e.substr(1));
            for (auto& [i,arg] : edge.arguments)
                if (target->parameters[i].second == e.substr(1)) bound = callback(caller,arg);
            result.insert(bound.begin(),bound.end());
        }
        return result;
    };

    // Global initializers run before the selected entry point.
    if (!graph[&startup].empty()) for (auto f : order)
        if (f->associated.empty() && (f->name == "main" || label(*f,"@entry")))
            graph[f].push_back({f->line,f->column,{&startup,{}},{},{},startup.name});

    // A later assignment can affect an earlier call on the next loop iteration.
    for (auto& [fn,names] : reassigned)
        if (!names.empty() && !label(*fn,"@pure"))
            graph[fn].push_back({fn->line,fn->column,{}, {}, {"unknown"},"reassigned callback"});
    std::map<Fn,std::set<Fn>> callers;
    for (auto f : order) for (auto& edge : graph[f]) {
        if (edge.target.function) callers[edge.target.function].insert(f);
        for (auto& [_,arg] : edge.arguments) if (arg.function) callers[arg.function].insert(f);
    }
    std::deque<Fn> work(order.begin(),order.end());
    std::set<Fn> queued(order.begin(),order.end());
    std::map<Fn,std::map<std::string,const Edge*>> witness;
    while (!work.empty()) {
        auto f = work.front();
        work.pop_front();
        queued.erase(f);
        bool changed = false;
        for (auto& edge : graph[f]) for (auto& e : instantiate(f,edge))
            if (f->inferredEffects.insert(e).second) {
                witness[f][e] = &edge;
                changed = true;
            }
        if (changed) for (auto caller : callers[f])
            if (queued.insert(caller).second) work.push_back(caller);
    }

    checkStartup();

    // Зависимость получает только то, что ей разрешили в monoscript.toml. Чьё это место, видно по файлу строки.
    // state.* не спрашиваем: это память самой программы, а не доступ наружу
    const auto refuse = [&](const project::Package& package, const std::string& e, const Edge& edge, const std::string& name) {
        if (e.starts_with('$') || e.starts_with("state.") || package.allowed.contains(e)) return;
        Set wanted = package.allowed;
        wanted.insert(e);
        diagnostics.reportWithHint(edge.line, edge.column, "",
            "[E0423] Package '" + package.name + "' has no permission for effect '" + e + "'" + (name.empty() ? "" : " in " + shownName(name)),
            "allow it in " + project::MANIFEST + " of every package that depends on it: " + package.name + " = { path = \"...\", effects = [" + join(wanted, true) + "] }");
    };
    if (project::current()) for (auto f : order) {
        const auto owner = [&](int line) -> project::Package* {
            const std::string file = diagnostics.fileOf(line);
            auto package = file.empty() ? nullptr : project::ownerOf(file);
            return package && package->dependency ? package : nullptr;
        };
        if (label(*f,"@test")) continue; // в программу не попадает
        // Глобальные переменные и поля по умолчанию собраны из разных файлов, там смотрим каждый вызов
        if (f == &startup || f->name.ends_with(".<defaults>")) {
            for (auto& edge : graph[f])
                if (auto package = owner(edge.line)) for (auto& e : instantiate(f,edge)) refuse(*package, e, edge, "");
        } else if (auto package = f->body ? owner(f->line) : nullptr)
            for (auto& e : f->inferredEffects) refuse(*package, e, *witness[f].at(e), f->name);
    }

    std::map<int,Set> fixes;
    for (auto f : order) {
        for (auto& edge : graph[f]) for (auto& [i,arg] : edge.arguments) {
            auto target = edge.target.function;
            auto& name = target->parameters[i].second;
            bool pure = target->pureCallbacks.contains(name) || label(*target,"@pure");
            if (!pure && !target->callbackBounds.contains(name)) continue;
            if (pure &&
                !(arg.function ? label(*arg.function,"@pure") :
                    (!arg.parameter.empty() && (label(*f,"@pure") || f->pureCallbacks.contains(arg.parameter)))))
                diagnostics.report(edge.line,edge.column,"","[E0422] Callback '" + name + "' requires @pure");
            if (pure) continue;
            for (auto& e : callback(f,arg))
                if (!target->callbackBounds.at(name).contains(e))
                    diagnostics.report(edge.line,edge.column,"","[E0422] Callback '" + name + "' exceeds its effect bound: " + e);
        }
        if (!f->body || f->name.ends_with(".<defaults>")) continue;
        if (label(*f,"@pure")) for (auto& e : f->declaredEffects)
            if (e != "ffi" && e != "mem.unsafe")
                diagnostics.report(f->line,f->column,"","[E0421] Effect '" + e + "' conflicts with @pure");
        if (label(*f,"@pure")) for (auto& e : f->inferredEffects)
            if (e != "ffi" && e != "mem.unsafe") {
                auto site = witness[f].at(e);
                diagnostics.report(site->line,site->column,"","[E0421] @pure function has effect '" + e + "'");
            }
        bool explicitBound = f->effectsDeclared;
        bool local = !f->library && !f->isLambda;
        bool required = label(*f,"@strict") || (local && options.effectsStrict);
        Set missing;
        for (auto& e : f->inferredEffects) if (!f->declaredEffects.contains(e)) missing.insert(e);
        if (options.effects && local && explicitBound) {
            Set unused;
            for (auto& e : f->declaredEffects) if (!f->inferredEffects.contains(e)) unused.insert(e);
            if (!unused.empty()) diagnostics.warn(f->line, f->column, "Unused declared effects: " + join(unused));
        }
        if (missing.empty() || (!explicitBound && label(*f,"@pure"))) continue;
        if (options.fixEffects && local && !explicitBound && !missing.contains("unknown")) {
            auto& names = fixes[diagnostics.displayLine(f->line)];
            names.insert(missing.begin(),missing.end());
            continue;
        }
        if (!explicitBound && !required && !(local && (options.effects || options.fixEffects))) continue;
        auto names = f->declaredEffects;
        names.insert(missing.begin(),missing.end());
        // Each effect has its own witness and source location.
        for (const auto& e : missing) {
            auto site = witness[f].at(e);
            std::string trace = f->name;
            std::set<Fn> seen;
            for (Fn step = f; step && seen.insert(step).second && witness[step].contains(e);) {
                auto edge = witness[step].at(e);
                trace += " -> " + edge->name;
                step = edge->target.function;
                if (step && !witness[step].contains(e)) {
                    for (auto& [index,arg] : edge->arguments) {
                        if (!arg.function || !summary(step).contains("$"+step->parameters[index].second)) continue;
                        if (!summary(arg.function).contains(e)) continue;
                        trace += " -> " + arg.function->name;
                        step = arg.function;
                        break;
                    }
                }
            }
            auto msg = "[E0421] undeclared effect '" + join({e}) + "' in " + f->name;
            auto hint = trace + (e == "unknown" ? ". The compiler cannot tell what this call does, accept it" : ". Use") +
                (e == "unknown" ? " with" : "") + " @effects(" + join(names) + ")";
            if (explicitBound || required) diagnostics.reportWithHint(site->line,site->column,"",msg,hint);
            else diagnostics.warn(site->line,site->column,msg,hint);
        }
    }
    if (options.fixEffects) applyFixes(options.inputFile, fixes);
    if (!options.effectsJson && !options.effects) return;
    if (options.effectsJson) std::cout << "[";
    bool first = true;
    for (auto f : order) {
        if (f == &startup || f->name.ends_with(".<defaults>") || (f->library && !options.verbose)) continue;
        auto name = f->associated.empty() ? shownName(f->name) : f->associated + "." + f->name;
        if (options.effectsJson) {
            if (!first) std::cout << ",";
            first = false;
            std::cout << "\n  {\"function\":" << std::quoted(name)
                << ",\"line\":" << diagnostics.displayLine(f->line)
                << ",\"declared\":" << (f->effectsDeclared ? "["+join(f->declaredEffects,true)+"]" : "null")
                << ",\"inferred\":[" << join(f->inferredEffects,true) << "]}";
        } else if (options.effects) std::cout << name << "  @effects(" << join(f->inferredEffects) << ")\n";
    }
    if (options.effectsJson) std::cout << "\n]\n";
}
