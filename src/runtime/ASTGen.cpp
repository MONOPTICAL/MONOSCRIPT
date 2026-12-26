#include "../loader/headers/project.h"
#include "headers/ASTVisitors.h"
#include "headers/CodeGenHandlers.h"
#include "../CLI/headers/ui.h"
#include "../loader/headers/loader.h"
#include "../errors/headers/ErrorEngine.h"
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Verifier.h>
#include <llvm/IR/Type.h>           // <<< Убедитесь, что этот include есть
#include <llvm/IR/DerivedTypes.h>   // <<< И этот тоже
#include <llvm/Support/raw_ostream.h> // <<< Добавлено для преобразования типа в строку
#include <cmath>
#include <limits>
#include <set>
#include <string>
#include <string_view>
#include <vector>                   // <<< Добавлено для std::vector
#include "headers/TOMLstd.h" // <<< Добавлено для TOML

// Конструктор
ASTGen::ASTGen(CodeGenContext& context) : context(context), result(nullptr) {}

// Получить результат последнего посещенного узла
llvm::Value* ASTGen::getResult() const { 
    return result; 
}

// Вспомогательная функция для вывода предупреждений
void ASTGen::LogWarning(const std::string& message) {
#if DEBUG
    std::cerr << "Warning: " << message << std::endl;
#endif
}

// Реализации методов visitor для всех узлов AST
void ASTGen::visit(SimpleTypeNode& node) {
    LogWarning("visit не реализован для SimpleTypeNode: " + node.name);
    result = nullptr;
}

void ASTGen::visit(GenericTypeNode& node) {
    LogWarning("visit не реализован для GenericTypeNode: " + node.baseName);
    result = nullptr;
}

llvm::Function* declarePlugin(CodeGenContext& context, const FunctionNode& node, llvm::FunctionType* type, const std::string& symbol); // codegen/Plugins.cpp

// Объявляет функцию в модуле или возвращает уже объявленную
llvm::Function* declareUserFunction(CodeGenContext& context, FunctionNode& node) {
    // Метод P.get не конфликтует ни с функцией get, ни с get другой структуры, ни с get из namespace P
    const std::string symbol = node.associated.empty() ? node.name : "method " + node.associated + "." + node.name;

    if (llvm::Function* existing = context.TheModule->getFunction(symbol)) {
        if (existing->hasFnAttribute("ms.ffi")) throw std::runtime_error("C symbol conflicts with MONOSCRIPT function: " + symbol);
        return existing; // Если функция уже объявлена, возвращаем её
    }

    std::vector<llvm::Type*> paramTypes;
    for (auto& param : node.parameters) {
        paramTypes.push_back(context.getLLVMType(param.first, context.TheContext)); // Получаем LLVM-тип параметра функции
    }

    bool isMain = node.associated.empty() && (node.name == "main" || std::find(node.labels.begin(), node.labels.end(), "@entry") != node.labels.end());
    llvm::Type* returnLLVMType = llvm::Type::getVoidTy(context.TheContext);
    if (node.returnType) {
        returnLLVMType = context.getLLVMType(node.returnType, context.TheContext);
    }
    if (isMain) {
        returnLLVMType = llvm::Type::getInt32Ty(context.TheContext);
    }

    if (!node.pluginPath.empty())
        return declarePlugin(context, node, llvm::FunctionType::get(returnLLVMType, paramTypes, false), symbol);
    if (!node.foreignLibrary.empty()) {
        auto type = llvm::FunctionType::get(returnLLVMType, paramTypes, false);
        auto module = context.TheModule.get();
        auto raw = module->getFunction(node.foreignSymbol);
        if (raw && (!raw->hasFnAttribute("ms.ffi") || raw->getFunctionType() != type || !raw->isDeclaration() ||
                    raw->getFnAttribute("ms.ffi").getValueAsString() != node.foreignLibrary))
            throw std::runtime_error("Conflicting external declaration: " + node.foreignSymbol);
        if (!raw) raw = llvm::Function::Create(type, llvm::Function::ExternalLinkage, node.foreignSymbol, module);
        raw->addFnAttr("ms.ffi", node.foreignLibrary);
        // abs из чужой библиотеки это не abs из C: LLVM не должен считать его сам
        static const std::set<std::string> standard = {"c", "m", "ucrtbase", "msvcrt"};
        if (!standard.contains(node.foreignLibrary)) raw->addFnAttr(llvm::Attribute::NoBuiltin);
        auto wrapper = llvm::Function::Create(type, llvm::Function::InternalLinkage, symbol, module);
        llvm::IRBuilder<> builder(llvm::BasicBlock::Create(context.TheContext, "entry", wrapper));
        std::vector<llvm::Value*> args;
        for (auto& arg : wrapper->args()) args.push_back(&arg);
        auto value = builder.CreateCall(raw, args);
        // SysV promotes the ABI register for narrow C integers.
        auto extend = [](const std::string& type) {
            if (type == "i8" || type == "i16") return llvm::Attribute::SExt;
            if (type == "u8" || type == "u16" || type == "char") return llvm::Attribute::ZExt;
            return llvm::Attribute::None;
        };
        if (auto attr = extend(node.returnType->toString()); attr != llvm::Attribute::None) {
            raw->addRetAttr(attr);
            value->addRetAttr(attr);
        }
        for (unsigned i = 0; i < node.parameters.size(); ++i)
            if (auto attr = extend(node.parameters[i].first->toString()); attr != llvm::Attribute::None) {
                raw->addParamAttr(i, attr);
                value->addParamAttr(i, attr);
            }
        if (returnLLVMType->isVoidTy()) builder.CreateRetVoid();
        else builder.CreateRet(value);
        return wrapper;
    }
    if (node.isLambda) paramTypes.push_back(context.Builder.getPtrTy()); // Объект замыкания
    paramTypes.push_back(context.Builder.getPtrTy());
    llvm::FunctionType* funcType = llvm::FunctionType::get(returnLLVMType, paramTypes, false);
    auto function = llvm::Function::Create(funcType, llvm::Function::InternalLinkage, symbol, context.TheModule.get());
    function->addFnAttr("ms.panic_context");
    return function;
}

static bool isTest(const std::shared_ptr<ASTNode>& n) {
    auto function = std::dynamic_pointer_cast<FunctionNode>(n);
    return function && std::find(function->labels.begin(), function->labels.end(), "@test") != function->labels.end();
}

static void finishTestStart(CodeGenContext& context, ProgramNode& node, llvm::BasicBlock* startBlock) {
    auto& B = context.Builder;
    B.SetInsertPoint(startBlock);
    auto report = context.getOrDeclareFunction("ms_test_report",
        llvm::FunctionType::get(B.getVoidTy(), {B.getPtrTy(), B.getPtrTy(), B.getPtrTy()}, false));
    for (auto& n : node.body) {
        if (!isTest(n)) continue;
        auto& test = static_cast<FunctionNode&>(*n);
        if (test.library && project::current()) continue; // ms test запускает каждый файл проекта сам
        llvm::Function* function = context.TheModule->getFunction(test.name);
        llvm::Value* returned = B.CreateCall(function, {context.PanicContext});
        
        llvm::Value* result = function->getReturnType()->isVoidTy() ? llvm::ConstantPointerNull::get(B.getPtrTy()) : returned;
        B.CreateCall(report, {B.CreateGlobalString(shownName(test.name)), context.PanicContext, result});
    }
    auto summary = context.getOrDeclareFunction("ms_test_summary", llvm::FunctionType::get(B.getInt32Ty(), false));
    B.CreateRet(B.CreateCall(summary));
    B.ClearInsertionPoint();
}

// Функции замыканий, которые точно лежат в значении func: только что созданное замыкание, переменная с единственной
// записью и func, захваченные такой лямбдой. Остальное поймает копировщик при запуске
static void closureTargets(llvm::Value* value, std::set<llvm::Value*>& seen, std::vector<llvm::Function*>& targets) {
    if (!seen.insert(value).second) return;
    if (auto load = llvm::dyn_cast<llvm::LoadInst>(value)) {
        auto slot = llvm::dyn_cast<llvm::AllocaInst>(load->getPointerOperand());
        llvm::Value* stored = nullptr;
        int stores = 0;
        if (slot) for (auto user : slot->users())
            if (auto store = llvm::dyn_cast<llvm::StoreInst>(user); store && store->getPointerOperand() == slot) {
                stored = store->getValueOperand();
                ++stores;
            }
        if (stores == 1) closureTargets(stored, seen, targets);
        return;
    }
    if (!llvm::isa<llvm::CallInst>(value)) return;
    llvm::Function* target = nullptr;
    for (auto user : value->users())
        if (auto store = llvm::dyn_cast<llvm::StoreInst>(user); store && store->getPointerOperand() == value)
            if (auto function = llvm::dyn_cast<llvm::Function>(store->getValueOperand())) target = function;
    if (!target) return;
    targets.push_back(target);
    for (auto user : value->users())
        if (auto slot = llvm::dyn_cast<llvm::GetElementPtrInst>(user))
            for (auto inner : slot->users())
                if (auto store = llvm::dyn_cast<llvm::StoreInst>(inner); store && store->getPointerOperand() == slot)
                    closureTargets(store->getValueOperand(), seen, targets);
}

// Код задачи (функция spawn и всё, что она зовёт или берёт как значение) не трогает изменяемые глобальные:
// их делили бы потоки. Проверяем по готовому IR, так видны и методы, и операторы, и лямбды.
// Если значение func видно на месте, это ошибка компиляции, иначе его копировщик откажет при запуске
static void checkSpawnGlobals(CodeGenContext& context) {
    if (context.SharedGlobals.empty()) return;
    for (const auto& [value, line, how] : context.SentFunctions) {
        std::set<llvm::Value*> traced;
        std::vector<llvm::Function*> work;
        closureTargets(value, traced, work);
        const std::set<llvm::Function*> starts(work.begin(), work.end());
        std::set<llvm::Function*> seen = starts;
        while (!work.empty()) {
            llvm::Function* function = work.back();
            work.pop_back();
            for (auto& block : *function)
                for (auto& instruction : block)
                    for (auto& operand : instruction.operands()) {
                        if (auto global = llvm::dyn_cast<llvm::GlobalVariable>(operand.get())) {
                            if (auto it = context.SharedGlobals.find(global); it != context.SharedGlobals.end()) {
                                ErrorEngine::getInstance().report(line, 0, "", std::string(how == "spawn" ? "spawn: the task" : "send: the func value") + " uses " + it->second.name
                                    + (!starts.count(function) ? " in " + function->getName().str() : "")
                                    + ", " + it->second.reason + ". Pass the value into the lambda or send it through a channel");
                                exit(1);
                            }
                        }
                        if (auto callee = llvm::dyn_cast<llvm::Function>(operand.get()); callee && !callee->isDeclaration() && seen.insert(callee).second)
                            work.push_back(callee);
                    }
        }
    }

    // От функций, которые трогают глобальную, идём к тем, кто их зовёт
    std::map<llvm::Function*, std::set<llvm::Function*>> usedBy;
    std::map<llvm::Function*, std::string> touches;
    std::vector<llvm::Function*> work;
    for (auto& function : *context.TheModule)
        for (auto& block : function)
            for (auto& instruction : block)
                for (auto& operand : instruction.operands()) {
                    if (auto global = llvm::dyn_cast<llvm::GlobalVariable>(operand.get())) {
                        auto it = context.SharedGlobals.find(global);
                        if (it != context.SharedGlobals.end() && touches.emplace(&function, it->second.name).second) work.push_back(&function);
                    } else if (auto callee = llvm::dyn_cast<llvm::Function>(operand.get())) usedBy[callee].insert(&function);
                }
    while (!work.empty()) {
        llvm::Function* function = work.back();
        work.pop_back();
        for (auto user : usedBy[function])
            if (touches.emplace(user, touches[function]).second) work.push_back(user);
    }
    auto& b = context.Builder;
    llvm::IRBuilderBase::InsertPointGuard guard(b);
    for (const auto& [copier, target, name] : context.ClosureCopiers) {
        auto found = touches.find(target);
        if (found == touches.end()) continue;
        copier->deleteBody(); // Делает функцию внешней
        copier->setLinkage(llvm::Function::InternalLinkage);
        b.SetInsertPoint(llvm::BasicBlock::Create(context.TheContext, "entry", copier));
        b.CreateCall(context.getOrDeclareFunction("ms_copy_refuse", llvm::FunctionType::get(b.getVoidTy(), {b.getPtrTy(), b.getPtrTy()}, false)),
            {copier->getArg(1), context.createString((name.empty() ? "a func value" : name) + " uses " + found->second + ", it cannot be passed to another thread")});
        b.CreateRet(copier->getArg(0));
    }
}

// Завершает стартовую функцию: вызывает функцию пользователя и возвращает её код.
// Стартовая функция становится настоящим main, поэтому JIT и собранный файл запускаются одинаково
static void finishStartFunction(CodeGenContext& context, ProgramNode& node, llvm::BasicBlock* startBlock) {
    llvm::Function* start = context.StartFunction; // Получаем указатель на стартовую функцию
    context.StartFunction = nullptr; // Сбрасываем наху указатель чтобы случайно ещё один раз не использовать

    if (CodeGenContext::TestMode) {
        finishTestStart(context, node, startBlock);
        if (llvm::Function* userMain = context.TheModule->getFunction("main")) userMain->setName("__ms_user_main");
        start->setName("main");
        return;
    }

    // Получаем главную функцию программы, или main или любая другая у которой есть label "@entry"
    llvm::Function* entry = context.TheModule->getFunction(CodeGenContext::findEntryName(node));
    if (!entry) {
        // Запускать нечего, об этом сообщит тот, кто запускает
        start->eraseFromParent();
        return;
    }

    context.Builder.SetInsertPoint(startBlock); // Устанавливаем точку вставки в начало стартовой функции
    std::vector<llvm::Value*> arguments;
    for (unsigned i = 0; i + 1 < entry->arg_size(); ++i)
        arguments.push_back(llvm::Constant::getNullValue(entry->getArg(i)->getType()));
    context.Builder.CreateRet(context.emitCall(entry, arguments)); // Создаём возврат из стартовой функции с результатом вызова главной функции программы
    context.Builder.ClearInsertionPoint(); // Очищаем точку вставки, чтобы больше не вставлять инструкции в стартовую функцию

    // Переименовываем пользовательскую main, чтобы не было конфликта с нашей стартовой функцией
    if (llvm::Function* userMain = context.TheModule->getFunction("main")) {
        userMain->setName("__ms_user_main");
    }

    // Переименовываем стартовую функцию в main, чтобы она стала точкой входа программы
    start->setName("main");
}

void ASTGen::visit(ProgramNode& node) {
    LogWarning("visit для ProgramNode: выполняю обработку " + std::to_string(node.body.size()) + " узлов");
    result = nullptr;

    // Раскладка структур нужна раньше всего: P() можно вызвать до объявления структуры
    // TODO: Локальных структур нет, они все переносятся в глобалку
    for (auto& n : node.body) {
        if (auto structure = std::dynamic_pointer_cast<StructNode>(n); structure && structure->typeParameters.empty()) {
            Objects::registerStruct(context, *structure);
        }
    }

    // Сигнатуры методов в стркутурах объявляем заранее, чтобы методы можно было вызывать до их определения
    for (auto& [name, layout] : context.Structs) {
        for (auto& [methodName, method] : layout.methods) {
            declareUserFunction(context, *method);
        }
    }

    // И так же с функциями объявляем сигнатуры заранее, чтобы их можно было вызывать до определения
    auto declare = [&](const std::shared_ptr<ASTNode>& n) {
        if (isTest(n) && !CodeGenContext::TestMode) return; // Тесты не попадают ни в run, ни в бинарник
        if (auto function = std::dynamic_pointer_cast<FunctionNode>(n); function && function->associated.empty() && function->typeParameters.empty()) {
            declareUserFunction(context, *function);
        }
    };
    for (auto& n : node.body) {
        declare(n);
        // Функции namespace уже названы ns.f семантикой, объявляем их наравне с глобальными
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(n))
            if (auto block = std::dynamic_pointer_cast<BlockNode>(ns->body))
                for (auto& statement : block->statements) declare(statement);
    }

    // Старт принимает argc и argv как C main: собранный файл получает их от ОС, JIT от ms run
    context.StartFunction = llvm::Function::Create(
        llvm::FunctionType::get(llvm::Type::getInt32Ty(context.TheContext), {context.Builder.getInt32Ty(), context.Builder.getPtrTy()}, false),
        llvm::Function::ExternalLinkage, "__ms_start", context.TheModule.get()
    ); // Создаём стартовую функцию программы, которая будет вызываться первой
    llvm::BasicBlock* startBlock = llvm::BasicBlock::Create(context.TheContext, "entry", context.StartFunction);

    context.Builder.SetInsertPoint(startBlock); // Переходим в entry

    // Инициализируем контекст паники и стек программы
    context.PanicContext = context.createEntryAlloca(context.getPanicStruct(), "panic.context");
    context.Builder.CreateStore(llvm::Constant::getNullValue(context.getPanicStruct()), context.PanicContext);
    context.Builder.CreateCall(context.getOrDeclareFunction("ms_rt_init",
        llvm::FunctionType::get(llvm::Type::getVoidTy(context.TheContext), false)));
    context.Builder.CreateCall(context.getOrDeclareFunction("ms_rt_set_args",
        llvm::FunctionType::get(llvm::Type::getVoidTy(context.TheContext), {context.Builder.getInt32Ty(), context.Builder.getPtrTy()}, false)),
        {context.StartFunction->getArg(0), context.StartFunction->getArg(1)});
    context.Builder.CreateCall(context.getOrDeclareFunction("ms_stack_init",
        llvm::FunctionType::get(llvm::Type::getVoidTy(context.TheContext), {context.Builder.getPtrTy()}, false)), {context.PanicContext});

    // После инициализации контекста паники и стека можно продолжать генерацию кода программы
    context.Builder.ClearInsertionPoint();

    // Структуры из namespace и копии шаблонов семантика ставит в начало программы, раньше глобальных
    // переменных, которые читают значения полей (Kind.Null). Конструкторы уже объявлены в registerStruct,
    // поэтому тела структур генерируются после всех глобальных объявлений
    std::vector<std::shared_ptr<ASTNode>> structs;
    std::function<void(const std::shared_ptr<ASTNode>&)> emit = [&](const std::shared_ptr<ASTNode>& n) {
        if (!n) return;
        if (isTest(n) && !CodeGenContext::TestMode) return;
        if (std::dynamic_pointer_cast<StructNode>(n)) { structs.push_back(n); return; }

        // Тело namespace это те же глобальные объявления: переменные тоже идут в стартовую функцию
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(n)) {
            if (auto block = std::dynamic_pointer_cast<BlockNode>(ns->body))
                for (auto& statement : block->statements) emit(statement);
            return;
        }

        // Глобальные переменные инициализируются в стартовой функции в порядке объявления
        if (std::dynamic_pointer_cast<VariableAssignNode>(n)) {
            context.CurrentLine = n->line;
            context.Builder.SetInsertPoint(startBlock);
            n->accept(*this);
            startBlock = context.Builder.GetInsertBlock(); // Выражение могло создать новые блоки
            context.Builder.ClearInsertionPoint(); // Очищаем точку вставки после обработки глобальной переменной
            return;
        }

        n->accept(*this);
        // Результат последнего узла становится результатом программы
    };
    for (auto& n : node.body) emit(n);
    for (auto& n : structs) n->accept(*this);

    checkSpawnGlobals(context);
    finishStartFunction(context, node, startBlock);

    // LLVM сам зовёт функции C по имени: a ** b это pow, a % b это fmod. Своя pow не должна попасться ему под руку
    for (auto& function : *context.TheModule)
        if (function.hasLocalLinkage()) function.setName("ms." + function.getName().str());

    // Программу уже приняла семантика, поэтому неверный IR это баг кодгена, а не ошибка пользователя. LLVM о нём сам
    // не скажет, программа упала бы или посчитала не то. Код 70, а не 1: тест с ним падает, даже если ждал ошибку
    std::string invalid;
    llvm::raw_string_ostream details(invalid);
    if (llvm::verifyModule(*context.TheModule, &details)) {
        ErrorEngine::getInstance().print({.message = "Compiler bug: invalid code was generated for this program",
            .hint = "this is not a mistake in your code. Please report it and attach the program and the text below"});
        std::cerr << details.str() << std::endl;
        exit(70);
    }
#if DEBUG
    context.TheModule->print(llvm::outs(), nullptr);
#endif
}

void ASTGen::visit(FunctionNode& node) {
    if (!node.foreignLibrary.empty()) return;
    if (!node.typeParameters.empty()) return; // Генерируются только копии шаблона
    LogWarning("visit не полностью реализован для FunctionNode: " + node.name);
    ui::stageDetail(node.name); // Отображаем детали текущей стадии для функции

    // Сохраняем текущую точку вставки
    llvm::BasicBlock* currentBlock = nullptr;
    llvm::Function* currentFunction = nullptr;
    
    // Сохраняем текущую точку вставки и функцию, чтобы можно было восстановить их после генерации кода функции
    if (context.Builder.GetInsertBlock()) {
        currentBlock = context.Builder.GetInsertBlock();
        currentFunction = currentBlock->getParent();
    }

    bool isMain = node.associated.empty() && (node.name == "main" || std::find(node.labels.begin(), node.labels.end(), "@entry") != node.labels.end());

    // Создаем минимальную заглушку функции
    llvm::Function* func = declareUserFunction(context, node);
    llvm::Type* returnLLVMType = func->getReturnType();

    // Сохраняем текущий контекст возврата и контекст паники, чтобы можно было восстановить их после генерации кода функции
    auto outerReturnType = context.CurrentReturnType;
    context.CurrentReturnType = node.returnType;
    const bool outerLibrary = context.LibraryCode;
    context.LibraryCode = node.library; // Копия шаблона из mono.* генерируется в месте вызова, но строки паники всё равно прячет
    auto outerPanicContext = context.PanicContext;
    auto outerReturn = context.pendingReturn;
    context.pendingReturn = {};
    auto outerLoopEnds = std::move(context.loopEndBlocks);
    auto outerLoopConds = std::move(context.loopCondBlocks);
    auto outerResultHandlers = std::move(context.ResultHandlers);
    auto outerPanicHandlers = std::move(context.PanicHandlers);

    // Очищаем обработчики результатов и паники для новой функции
    context.ResultHandlers.clear(); context.PanicHandlers.clear();
    context.PanicContext = func->getArg(func->arg_size() - 1);
    context.PanicContext->setName("panic.context");

    // Создаем блок входа в функцию
    llvm::BasicBlock* entryBlock = llvm::BasicBlock::Create(
        context.TheContext, "entry", func);
    context.Builder.SetInsertPoint(entryBlock);
    
    // Сохраняем старую таблицу символов и создаем новую
    auto oldNamedValues = context.NamedValues;
    // Тело локальной функции не должно видеть alloca внешней: остаются только глобальные
    std::erase_if(context.NamedValues, [](const auto& entry) { return !llvm::isa_and_nonnull<llvm::GlobalValue>(entry.second); });
    
    // Обрабатываем параметры функции
    unsigned idx = 0;
    for (auto &arg : func->args()) {
        if (idx == node.parameters.size()) break; // Прекращаем обработку параметров, если достигли конца списка параметров функции
        arg.setName(node.parameters[idx++].second); // Устанавливаем имя аргумента функции согласно имени параметра в AST
        // Параметр это обычная переменная: его можно читать и присваивать
        llvm::AllocaInst* paramSlot = context.createEntryAlloca(arg.getType(), arg.getName().str()); // Создаём alloca для параметра функции в начале блока
        context.Builder.CreateStore(&arg, paramSlot); // Сохраняем значение параметра в выделенной памяти
        context.NamedValues[arg.getName().str()] = paramSlot;
    }

    // Лямбда: захваченные значения лежат в объекте замыкания {функция, захваченное...} и становятся локальными
    if (node.isLambda) {
        llvm::Value* closure = func->getArg(node.parameters.size());
        closure->setName("closure");
        auto layout = context.getClosureStruct(node.captures);
        for (size_t i = 0; i < node.captures.size(); i++) {
            auto type = layout->getElementType(i + 2);
            auto slot = context.createEntryAlloca(type, node.captures[i].second);
            context.Builder.CreateStore(context.Builder.CreateLoad(type, context.Builder.CreateStructGEP(layout, closure, i + 2)), slot);
            context.NamedValues[node.captures[i].second] = slot;
        }
    }

    // Переполнение стека это обычная паника: указатель стека ниже предела из ms_stack_init
    {
        auto limit = context.Builder.CreateLoad(context.Builder.getPtrTy(),
            context.Builder.CreateStructGEP(context.getPanicStruct(), context.PanicContext, 3), "stack.limit");
        auto overflow = llvm::BasicBlock::Create(context.TheContext, "stack.overflow", func);
        auto fine = llvm::BasicBlock::Create(context.TheContext, "stack.ok", func);
        context.Builder.CreateCondBr(context.Builder.CreateICmpULT(context.Builder.CreateStackSave("sp"), limit), overflow, fine);
        context.Builder.SetInsertPoint(overflow);
        context.emitPanic("stack overflow", node.line);
        context.Builder.SetInsertPoint(fine);
    }

    auto& builder = context.Builder;
    auto check = [&](const auto& condition, const std::string& kind) {
        context.CurrentLine = condition->line;
        auto type = condition->implicitCastTo ? condition->implicitCastTo : condition->inferredType;
        auto value = Arrays::emitValue(context, condition, type);
        auto ok = llvm::BasicBlock::Create(context.TheContext, kind + ".ok", func);
        auto fail = llvm::BasicBlock::Create(context.TheContext, kind + ".failed", func);
        builder.CreateCondBr(value, ok, fail);
        builder.SetInsertPoint(fail);
        context.emitPanic(kind + " failed in " + shownName(node.name), condition->line);
        builder.SetInsertPoint(ok);
    };
    for (auto& pre : node.contracts.pre) check(pre, "requires");
    for (auto& [name, expr] : node.contracts.snapshots) {
        auto type = expr->implicitCastTo ? expr->implicitCastTo : expr->inferredType;
        auto value = Arrays::emitValue(context, expr, type);
        auto slot = context.createEntryAlloca(value->getType(), name);
        builder.CreateStore(value, slot);
        context.NamedValues[name] = slot;
    }
    // Normal returns, including propagated errors, reach this block after all finally handlers.
    decltype(context.NamedValues) contractBindings;
    if (!node.contracts.post.empty()) {
        auto exit = llvm::BasicBlock::Create(context.TheContext, "ensures", func);
        auto slot = returnLLVMType->isVoidTy() ? nullptr : context.createEntryAlloca(returnLLVMType, "contract.result");
        context.pendingReturn = {exit, slot};
        contractBindings = context.NamedValues;
        if (slot) contractBindings["result"] = slot;
    }
    if (node.body) node.body->accept(*this);
    if (auto block = builder.GetInsertBlock(); block && !block->getTerminator()) {
        if (returnLLVMType->isVoidTy()) context.emitReturn();
        else if (isMain) context.emitReturn(llvm::ConstantInt::get(returnLLVMType, 0));
        else builder.CreateUnreachable();
    }
    if (!node.contracts.post.empty()) {
        auto handler = context.pendingReturn;
        context.pendingReturn = {};
        builder.SetInsertPoint(handler.block);
        context.NamedValues = std::move(contractBindings);
        for (auto& post : node.contracts.post) check(post, "ensures");
        context.emitReturn(handler.slot ? builder.CreateLoad(returnLLVMType, handler.slot) : nullptr);
    }

    // Восстанавливаем старую таблицу символов
    context.NamedValues = oldNamedValues;
    context.CurrentReturnType = outerReturnType;
    context.LibraryCode = outerLibrary;
    context.PanicContext = outerPanicContext;
    context.pendingReturn = outerReturn;
    context.loopEndBlocks = std::move(outerLoopEnds);
    context.loopCondBlocks = std::move(outerLoopConds);
    context.ResultHandlers = std::move(outerResultHandlers);
    context.PanicHandlers = std::move(outerPanicHandlers);
    
    result = func;

    context.Builder.ClearInsertionPoint();
}

void ASTGen::visit(StructNode& node) {
    if (!node.typeParameters.empty()) return; // Шаблон: генерируются только копии
    Objects::emitConstructor(context, node);
    for (auto& [name, method] : context.Structs.at(node.name).methods) {
        method->accept(*this);
    }
    result = nullptr;
}

void ASTGen::visit(BlockNode& node) {
    LogWarning("visit для BlockNode: выполняю обработку " + std::to_string(node.statements.size()) + " инструкций");
    result = nullptr;

    // Сохраняем точку вставки до генерации блока
    llvm::BasicBlock* prevBlock = context.Builder.GetInsertBlock();

    bool isInEntryBlock = (prevBlock && prevBlock->getName() == "entry");

    for (auto& stmt : node.statements) {
        if (!stmt) continue;

        // Из блока уже вышли: return, break, continue. Дальше код не выполнится, а LLVM не терпит инструкций после выхода.
        // Вложенную функцию всё равно создаём, её могли вызвать раньше
        if (prevBlock && prevBlock->getTerminator() && !dynamic_cast<FunctionNode*>(stmt.get())) continue;

        if (stmt->line > 0) context.CurrentLine = stmt->line;
        stmt->accept(*this);

        // Если это вложенная функция, то чтобы не терялась точка вставки
        if (dynamic_cast<FunctionNode*>(stmt.get()) && prevBlock) {
            context.Builder.SetInsertPoint(prevBlock);
        }
        // Инструкция могла создать новые блоки: if, цикл, проверку деления. Продолжаем с последнего
        else if (prevBlock) {
            prevBlock = context.Builder.GetInsertBlock();
        }
    }

    // Восстанавливаем точку вставки после генерации блока
    if (prevBlock) 
    {
        context.Builder.SetInsertPoint(prevBlock);
    }
}

void ASTGen::visit(VariableAssignNode& node) {
    LogWarning("visit для VariableAssignNode: " + node.name);
    
    // _ ^= f(): значение вычисляется, а имя можно занимать повторно
    if (node.name == "_") context.NamedValues.erase("_"); 

    // Методы генерируются после всех глобальных, поэтому локальная x может встретить здесь глобальную x из другого файла.
    // Повтор имени в одной области отвергла семантика: в функции это всегда новая переменная
    auto existing = context.NamedValues.find(node.name);
    const bool inFunction = context.Builder.GetInsertBlock()->getParent() != context.StartFunction;
    if (existing != context.NamedValues.end() && !(inFunction && llvm::isa_and_nonnull<llvm::GlobalValue>(existing->second))) {
        LogWarning("!!!Переменная " + node.name + " уже существует!!!");
        result = nullptr;
        return;
    }
    
    auto declaredType = node.inferredType ? node.inferredType : node.type;

    // Получаем тип переменной
    llvm::Type* varType;

#if DEBUG
    std::cerr << "Имя " << node.name << std::endl;
#endif

    if (node.inferredType) // Если есть выведенный тип, используем его
        varType = context.getLLVMType(node.inferredType, context.TheContext);
    else if(node.type) // Если есть явный тип, используем его
        varType = context.getLLVMType(node.type, context.TheContext);
    else 
        LogWarning("Не удалось получить тип для переменной " + node.name);
    
#if DEBUG
    std::cerr << "Тип переменной " << node.name << " : " << node.type->toString() << std::endl;
#endif

    LogWarning("Тип переменной поставлен");
    if (!varType) {
        LogWarning("Не удалось получить тип для переменной " + node.name);
        result = nullptr;
        return;
    }

    llvm::BasicBlock* currentBlock = context.Builder.GetInsertBlock(); // Получаем текущий блок 
    bool isGlobalContext = (currentBlock->getParent() == context.StartFunction); // Проверяем, находимся ли мы в глобальном контексте
    
    if (isGlobalContext) {
        result = Declarations::handleGlobalVariable(context, node, varType); // Обрабатываем глобальную переменную
        return;
    }
    
    if (Arrays::isLiteral(node.expression)) { // Если выражение является литералом массива
        result = Arrays::handleArrayInitialization(context, node, varType, declaredType); // Обрабатываем инициализацию массива
        return;
    }
    
    // Обычное присваивание (не массив или массив с одним выражением)
    result = Declarations::handleSimpleAssignment(context, node, varType);
}

void ASTGen::visit(ReassignMemberNode& node) {
    auto access = std::dynamic_pointer_cast<AccessExpression>(node.accessExpression);
    if (!access)
        throw std::runtime_error("Codegen Error: assignment target is not an element or field");

    if (node.isUnset) {
        llvm::Type* type = nullptr;
        llvm::Value* flag = nullptr;
        auto slot = Arrays::emitElementPtr(context, *access, type, false, &flag);
        if (!flag) throw std::runtime_error("Codegen Error: unset requires a late field");
        context.Builder.CreateStore(llvm::Constant::getNullValue(type), slot);
        context.Builder.CreateStore(context.Builder.getFalse(), flag);
        result = nullptr;
        return;
    }

    // Как в Python: сначала значение, потом место, куда оно запишется
    llvm::Value* value = nullptr;
    if (Arrays::isLiteral(node.expression)) {
        value = Arrays::emitLiteral(context, node.expression, node.inferredType);
    } else {
        node.expression->accept(*this);
        value = TypeConversions::loadValueIfPointer(context, getResult());
    }

    // m.x = 6: семантика свернула namespace, цель это сама глобальная переменная
    if (auto target = std::dynamic_pointer_cast<IdentifierNode>(access->expression); target && !access->nextAccess) {
        llvm::Type* type = context.getLLVMType(access->inferredType, context.TheContext);
        context.Builder.CreateStore(TypeConversions::convertNodeValue(context, value, type, node.expression, access->inferredType), context.NamedValues.at(target->name));
        result = nullptr;
        return;
    }

    llvm::Type* elementType = nullptr;
    llvm::Value* flag = nullptr;
    llvm::Value* elementPtr = Arrays::emitElementPtr(context, *access, elementType, true, &flag);
    context.Builder.CreateStore(TypeConversions::convertNodeValue(context, value, elementType, node.expression, node.accessExpression->inferredType), elementPtr);
    if (flag) context.Builder.CreateStore(context.Builder.getTrue(), flag);
    result = nullptr;
}

void ASTGen::visit(VariableReassignNode& node) {
    LogWarning("visit не реализован для VariableReassignNode: " + node.name);

    // Тип значения в переменной, а не её адреса
    llvm::Value* variable = context.NamedValues[node.name];
    llvm::Type* varType = nullptr;
    if (auto* local = llvm::dyn_cast<llvm::AllocaInst>(variable))
        varType = local->getAllocatedType();
    else if (auto* global = llvm::dyn_cast<llvm::GlobalVariable>(variable))
        varType = global->getValueType();
    if (!varType) {
        LogWarning("Не удалось получить тип для переменной " + node.name);
        result = nullptr;
        return;
    }

    // Генерируем код для присваивания
    result = Declarations::handleSimpleReassignment(context, node, varType);
}

void ASTGen::visit(IfNode& node) {
    LogWarning("visit для IfNode");

    // Генерируем код для условия
    node.condition->accept(*this);
    llvm::Value* condValue = getResult();
    if (!condValue) {
        LogWarning("Ошибка: не удалось вычислить условие");
        result = nullptr;
        return;
    }

    condValue = TypeConversions::loadValueIfPointer(context, condValue, "condition");
    if (!condValue->getType()->isIntegerTy(1)) {
        condValue = context.Builder.CreateICmpNE(
            condValue, 
            llvm::Constant::getNullValue(condValue->getType()),
            "ifcond"
        );
    }

    llvm::Function* function = context.Builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* thenBlock = llvm::BasicBlock::Create(context.TheContext, "then", function);
    llvm::BasicBlock* mergeBlock = llvm::BasicBlock::Create(context.TheContext, "ifcont", function);
    llvm::BasicBlock* elseBlock = nullptr;

    if (node.elseBlock) {
        elseBlock = llvm::BasicBlock::Create(context.TheContext, "else", function);
        context.Builder.CreateCondBr(condValue, thenBlock, elseBlock);
    } else {
        context.Builder.CreateCondBr(condValue, thenBlock, mergeBlock);
    }

    // Переменные каждой ветки живут только внутри неё
    auto outerNamedValues = context.NamedValues;

    context.Builder.SetInsertPoint(thenBlock);
    node.thenBlock->accept(*this);
    if (!context.Builder.GetInsertBlock()->getTerminator())
        context.Builder.CreateBr(mergeBlock);
    context.NamedValues = outerNamedValues;

    if (node.elseBlock) {
        context.Builder.SetInsertPoint(elseBlock);
        node.elseBlock->accept(*this);
        if (!context.Builder.GetInsertBlock()->getTerminator())
            context.Builder.CreateBr(mergeBlock);
        context.NamedValues = outerNamedValues;
    }

    context.Builder.SetInsertPoint(mergeBlock);
    result = nullptr;
}

// for x in a: x это копия числа или ссылка на объект, запись в x массив не меняет.
// Массив вычисляется один раз, поэтому a = [...] в теле цикла не влияет на обход
static void emitArrayFor(CodeGenContext& context, ASTGen& codeGen, ForNode& node) {
    llvm::Type* i32Type = llvm::Type::getInt32Ty(context.TheContext);
    llvm::Type* elementType = context.getLLVMType(node.varType, context.TheContext);

    node.iterable->accept(codeGen);
    llvm::Value* array = TypeConversions::loadValueIfPointer(context, codeGen.getResult(), "for.array");
    llvm::Value* length = context.getArrayLength(array);

    llvm::AllocaInst* index = context.createEntryAlloca(i32Type, "for.index");
    llvm::AllocaInst* element = context.createEntryAlloca(elementType, node.varName);
    context.Builder.CreateStore(context.Builder.getInt32(0), index);

    llvm::Function* function = context.Builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* condBlock = llvm::BasicBlock::Create(context.TheContext, "for.cond", function);
    llvm::BasicBlock* bodyBlock = llvm::BasicBlock::Create(context.TheContext, "for.body", function);
    llvm::BasicBlock* stepBlock = llvm::BasicBlock::Create(context.TheContext, "for.step", function);
    llvm::BasicBlock* endBlock = llvm::BasicBlock::Create(context.TheContext, "for.end", function);

    context.pushLoopContext(stepBlock, endBlock);
    context.Builder.CreateBr(condBlock);

    context.Builder.SetInsertPoint(condBlock);
    // push и pop внутри цикла меняют длину: обход по старой длине прочитал бы чужую память
    llvm::BasicBlock* changedBlock = llvm::BasicBlock::Create(context.TheContext, "for.changed", function);
    llvm::BasicBlock* sameBlock = llvm::BasicBlock::Create(context.TheContext, "for.same", function);
    context.Builder.CreateCondBr(context.Builder.CreateICmpNE(context.getArrayLength(array), length), changedBlock, sameBlock);
    context.Builder.SetInsertPoint(changedBlock);
    context.emitPanic("array changed during iteration", node.line);

    context.Builder.SetInsertPoint(sameBlock);
    llvm::Value* current = context.Builder.CreateLoad(i32Type, index, "for.current");
    context.Builder.CreateCondBr(context.Builder.CreateICmpSLT(current, length, "for.check"), bodyBlock, endBlock);

    auto outerNamedValues = context.NamedValues;
    context.NamedValues[node.varName] = element;

    // Длина не меняется, индекс всегда в границах: проверка здесь не нужна
    context.Builder.SetInsertPoint(bodyBlock);
    llvm::Value* elementPtr = context.Builder.CreateGEP(elementType, context.getArrayData(array), current, "for.element_ptr");
    context.Builder.CreateStore(context.Builder.CreateLoad(elementType, elementPtr, "for.element"), element);

    node.body->accept(codeGen);
    if (!context.Builder.GetInsertBlock()->getTerminator())
        context.Builder.CreateBr(stepBlock);

    context.NamedValues = outerNamedValues;

    context.Builder.SetInsertPoint(stepBlock);
    llvm::Value* step = context.Builder.CreateLoad(i32Type, index, "for.step.current");
    context.Builder.CreateStore(context.Builder.CreateAdd(step, context.Builder.getInt32(1), "for.next"), index);
    context.Builder.CreateBr(condBlock);

    context.Builder.SetInsertPoint(endBlock);
    context.popLoopContext();
}

// for c in s: строка не меняется, поэтому просто идём по байтам до нуля
static void emitStringFor(CodeGenContext& context, ASTGen& codeGen, ForNode& node) {
    llvm::Type* i8Type = context.Builder.getInt8Ty();
    llvm::Type* ptrType = context.Builder.getPtrTy();

    node.iterable->accept(codeGen);
    llvm::Value* text = TypeConversions::loadValueIfPointer(context, codeGen.getResult(), "for.string");

    llvm::AllocaInst* cursor = context.createEntryAlloca(ptrType, "for.cursor");
    llvm::AllocaInst* element = context.createEntryAlloca(i8Type, node.varName);
    context.Builder.CreateStore(text, cursor);

    llvm::Function* function = context.Builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* condBlock = llvm::BasicBlock::Create(context.TheContext, "for.cond", function);
    llvm::BasicBlock* bodyBlock = llvm::BasicBlock::Create(context.TheContext, "for.body", function);
    llvm::BasicBlock* stepBlock = llvm::BasicBlock::Create(context.TheContext, "for.step", function);
    llvm::BasicBlock* endBlock = llvm::BasicBlock::Create(context.TheContext, "for.end", function);

    context.pushLoopContext(stepBlock, endBlock);
    context.Builder.CreateBr(condBlock);

    context.Builder.SetInsertPoint(condBlock);
    llvm::Value* current = context.Builder.CreateLoad(ptrType, cursor, "for.current");
    llvm::Value* byte = context.Builder.CreateLoad(i8Type, current, "for.byte");
    context.Builder.CreateCondBr(context.Builder.CreateICmpNE(byte, context.Builder.getInt8(0)), bodyBlock, endBlock);

    auto outerNamedValues = context.NamedValues;
    context.NamedValues[node.varName] = element;

    context.Builder.SetInsertPoint(bodyBlock);
    context.Builder.CreateStore(byte, element);
    node.body->accept(codeGen);
    if (!context.Builder.GetInsertBlock()->getTerminator())
        context.Builder.CreateBr(stepBlock);

    context.NamedValues = outerNamedValues;

    context.Builder.SetInsertPoint(stepBlock);
    llvm::Value* step = context.Builder.CreateLoad(ptrType, cursor, "for.step.current");
    context.Builder.CreateStore(context.Builder.CreateConstGEP1_64(i8Type, step, 1, "for.next"), cursor);
    context.Builder.CreateBr(condBlock);

    context.Builder.SetInsertPoint(endBlock);
    context.popLoopContext();
}

// for x in ch: берём значения, пока канал не закрыт и не пуст
static void emitChanFor(CodeGenContext& context, ASTGen& codeGen, ForNode& node) {
    auto& b = context.Builder;
    llvm::Type* elementType = context.getLLVMType(node.varType, context.TheContext);

    node.iterable->accept(codeGen);
    llvm::Value* channel = TypeConversions::loadValueIfPointer(context, codeGen.getResult(), "for.chan");
    llvm::AllocaInst* slot = context.createEntryAlloca(b.getInt64Ty(), "for.slot");
    llvm::AllocaInst* element = context.createEntryAlloca(elementType, node.varName);

    llvm::Function* function = b.GetInsertBlock()->getParent();
    llvm::BasicBlock* condBlock = llvm::BasicBlock::Create(context.TheContext, "for.cond", function);
    llvm::BasicBlock* bodyBlock = llvm::BasicBlock::Create(context.TheContext, "for.body", function);
    llvm::BasicBlock* endBlock = llvm::BasicBlock::Create(context.TheContext, "for.end", function);

    context.pushLoopContext(condBlock, endBlock);
    b.CreateBr(condBlock);

    b.SetInsertPoint(condBlock);
    llvm::Value* hasNext = b.CreateCall(context.getOrDeclareFunction("ms_chan_next",
        llvm::FunctionType::get(b.getInt32Ty(), {b.getPtrTy(), b.getPtrTy()}, false)), {channel, slot}, "for.next");
    b.CreateCondBr(b.CreateICmpNE(hasNext, b.getInt32(0)), bodyBlock, endBlock);

    auto outerNamedValues = context.NamedValues;
    context.NamedValues[node.varName] = element;

    b.SetInsertPoint(bodyBlock);
    b.CreateStore(b.CreateLoad(elementType, slot, "for.value"), element);
    node.body->accept(codeGen);
    if (!b.GetInsertBlock()->getTerminator())
        b.CreateBr(condBlock);

    context.NamedValues = outerNamedValues;

    b.SetInsertPoint(endBlock);
    context.popLoopContext();
}

void ASTGen::visit(ForNode& node) {
    auto range = std::dynamic_pointer_cast<CallNode>(node.iterable);
    if (!range || range->callee != "range") {
        auto generic = std::dynamic_pointer_cast<GenericTypeNode>(node.iterable->inferredType);
        if (generic && generic->baseName == "chan")
            emitChanFor(context, *this, node);
        else if (node.iterable->inferredType && node.iterable->inferredType->toString() == "string")
            emitStringFor(context, *this, node);
        else if (Maps::isMap(node.iterable->inferredType))
            Maps::emitFor(context, *this, node);
        else
            emitArrayFor(context, *this, node);
        result = nullptr;
        return;
    }

    llvm::Type* counterType = context.getLLVMType(node.varType, context.TheContext);

    // Границы считаются один раз, до начала цикла, слева направо. range(n) это range(0, n)
    auto emitBound = [&](const std::shared_ptr<ASTNode>& bound) {
        bound->accept(*this);
        llvm::Value* value = TypeConversions::loadValueIfPointer(context, getResult(), "bound");
        return TypeConversions::convertValueToType(context, value, counterType, "bound_cast");
    };
    llvm::Value* first = range->arguments.size() == 2 ? emitBound(range->arguments[0]) : llvm::ConstantInt::get(counterType, 0);
    llvm::Value* limit = emitBound(range->arguments.back());

    llvm::AllocaInst* counter = context.createEntryAlloca(counterType, node.varName);
    context.Builder.CreateStore(first, counter);

    llvm::Function* function = context.Builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* condBlock = llvm::BasicBlock::Create(context.TheContext, "for.cond", function);
    llvm::BasicBlock* bodyBlock = llvm::BasicBlock::Create(context.TheContext, "for.body", function);
    llvm::BasicBlock* stepBlock = llvm::BasicBlock::Create(context.TheContext, "for.step", function);
    llvm::BasicBlock* endBlock = llvm::BasicBlock::Create(context.TheContext, "for.end", function);

    // continue идёт на шаг счётчика, а не на условие
    context.pushLoopContext(stepBlock, endBlock);

    context.Builder.CreateBr(condBlock);

    context.Builder.SetInsertPoint(condBlock);
    llvm::Value* current = context.Builder.CreateLoad(counterType, counter, "for.current");
    context.Builder.CreateCondBr(context.Builder.CreateICmpSLT(current, limit, "for.check"), bodyBlock, endBlock);

    // Переменные тела живут только внутри цикла
    auto outerNamedValues = context.NamedValues;
    context.NamedValues[node.varName] = counter;

    context.Builder.SetInsertPoint(bodyBlock);
    node.body->accept(*this);
    if (!context.Builder.GetInsertBlock()->getTerminator())
        context.Builder.CreateBr(stepBlock);

    context.NamedValues = outerNamedValues;

    context.Builder.SetInsertPoint(stepBlock);
    llvm::Value* step = context.Builder.CreateLoad(counterType, counter, "for.step.current");
    context.Builder.CreateStore(context.Builder.CreateAdd(step, llvm::ConstantInt::get(counterType, 1), "for.next"), counter);
    context.Builder.CreateBr(condBlock);

    context.Builder.SetInsertPoint(endBlock);
    context.popLoopContext();

    result = nullptr;
}

void ASTGen::visit(WhileNode& node) {
    LogWarning("visit для WhileNode");

    llvm::Function* function = context.Builder.GetInsertBlock()->getParent();

    llvm::BasicBlock* loopCondBlock = llvm::BasicBlock::Create(context.TheContext, "loop.cond", function);
    llvm::BasicBlock* loopBodyBlock = llvm::BasicBlock::Create(context.TheContext, "loop.body", function);
    llvm::BasicBlock* loopEndBlock = llvm::BasicBlock::Create(context.TheContext, "loop.end", function);

    // Сохраняем контекст цикла
    context.pushLoopContext(loopCondBlock, loopEndBlock);

    context.Builder.CreateBr(loopCondBlock);

    context.Builder.SetInsertPoint(loopCondBlock);
    node.condition->accept(*this);
    llvm::Value* condValue = getResult();
    if (!condValue) {
        LogWarning("Ошибка: не удалось вычислить условие для WhileNode");
        if (!context.Builder.GetInsertBlock()->getTerminator()) {
            context.Builder.CreateBr(loopEndBlock);
        }
        context.popLoopContext(); // Не забываем очистить стек при ошибке
        result = nullptr;
        return;
    }

    condValue = TypeConversions::loadValueIfPointer(context, condValue, "condition");
    if (!condValue->getType()->isIntegerTy(1)) {
        condValue = context.Builder.CreateICmpNE(
            condValue,
            llvm::Constant::getNullValue(condValue->getType()),
            "whilecond.tobool"
        );
    }
    context.Builder.CreateCondBr(condValue, loopBodyBlock, loopEndBlock);

    // Переменные тела живут только внутри цикла
    auto outerNamedValues = context.NamedValues;

    context.Builder.SetInsertPoint(loopBodyBlock);
    if (node.body) {
        node.body->accept(*this);
    }
    context.NamedValues = outerNamedValues;
    
    if (!context.Builder.GetInsertBlock()->getTerminator()) {
        context.Builder.CreateBr(loopCondBlock);
    }

    context.Builder.SetInsertPoint(loopEndBlock);

    // Восстанавливаем/очищаем контекст цикла
    context.popLoopContext();

    result = nullptr;
}

void ASTGen::visit(ReturnNode& node) {
    result = Statements::handleReturnStatement(context, node);
}

void ASTGen::visit(CallNode& node) {
    if (!node.ffiBuiltin.empty()) {
        result = emitForeign(node);
        return;
    }
    if (node.callee == "defined") {
        auto access = std::static_pointer_cast<AccessExpression>(node.arguments.at(0));
        llvm::Type* type = nullptr;
        llvm::Value* flag = nullptr;
        Arrays::emitElementPtr(context, *access, type, false, &flag);
        if (!flag) throw std::runtime_error("Codegen Error: defined requires a late field");
        result = context.Builder.CreateLoad(context.Builder.getInt1Ty(), flag, "defined");
        return;
    }
    LogWarning("visit не реализован для CallNode: " + node.callee);
    // Сначала в модуле ищем хуйню
    llvm::Function* calleeFunc = context.TheModule->getFunction(node.callee);
    // Символ C из extern программа зовёт через обёртку (netos.recv), а просто recv это канал. ms_* объявляет только std
    if (calleeFunc && calleeFunc->hasFnAttribute("ms.ffi") && !node.callee.starts_with("ms_")) calleeFunc = nullptr;

    // keep(x), где keep это параметр типа func: вызов по адресу
    if (node.functionValueType) {
        llvm::Value* closure;
        if (node.calleeValue) { // table["k"](3)
            node.calleeValue->accept(*this);
            closure = TypeConversions::loadValueIfPointer(context, getResult());
        } else {
            closure = context.Builder.CreateLoad(context.Builder.getPtrTy(), context.NamedValues.at(node.callee), "closure");
        }
        llvm::Value* call = Arrays::emitClosureCall(context, closure, node.functionValueType, node.arguments);
        result = call ? TypeConversions::applyCharCast(context, node, call) : nullptr;
        return;
    }

    if (!calleeFunc && node.callee == "copyInto") {
        Arrays::emitCopyInto(context, node);
        result = nullptr;
        return;
    }

    if (node.makeElementType || (!calleeFunc && (node.callee == "capacity" || node.callee == "reserve" || node.callee == "resize"))) {
        result = Arrays::emitSizing(context, node);
        return;
    }

    // Встроенная len(a). Функция с таким же именем важнее, семантика решила так же
    if (!calleeFunc && node.callee == "len") {
        node.arguments[0]->accept(*this);
        llvm::Value* collection = TypeConversions::loadValueIfPointer(context, getResult());
        auto lengthType = node.arguments[0]->inferredType;
        if (lengthType && lengthType->toString() == "string") {
            result = context.getStringLength(collection);
        } else {
            result = Maps::isMap(lengthType) ? Maps::emitLen(context, collection) : context.getArrayLength(collection);
        }
        return;
    }

    // cstr от строки это сама строка, от числа семантика заменила вызов на нужный toString_*
    if (!calleeFunc && node.callee == "cstr") {
        node.arguments[0]->accept(*this);
        result = TypeConversions::loadValueIfPointer(context, getResult());
        return;
    }

    // ok(x) и err(...): объект result нужного типа, тип ему дала семантика
    if (!calleeFunc && (node.callee == "ok" || node.callee == "err")) {
        llvm::StructType* layout = context.getResultStruct(node.inferredType);
        const uint64_t size = context.TheModule->getDataLayout().getTypeAllocSize(layout);
        llvm::Value* object = context.allocateObject(context.Builder.getInt64(size), true, node.callee);

        context.Builder.CreateStore(context.Builder.getInt8(node.callee == "ok"), context.Builder.CreateStructGEP(layout, object, 0));
        if (node.callee == "ok") {
            context.Builder.CreateStore(context.Builder.getInt32(0), context.Builder.CreateStructGEP(layout, object, 1));
            context.Builder.CreateStore(context.createString("", "no_error"), context.Builder.CreateStructGEP(layout, object, 2));
            if (!node.arguments.empty()) {
                auto valueType = std::dynamic_pointer_cast<GenericTypeNode>(node.inferredType)->typeParameters[0];
                context.Builder.CreateStore(Arrays::emitValue(context, node.arguments[0], valueType), context.Builder.CreateStructGEP(layout, object, 3));
            }
        } else {
            llvm::Value* code = node.arguments.size() == 2
                ? Arrays::emitValue(context, node.arguments[0], std::make_shared<SimpleTypeNode>("i32"))
                : context.Builder.getInt32(0);
            context.Builder.CreateStore(code, context.Builder.CreateStructGEP(layout, object, 1));
            context.Builder.CreateStore(Arrays::emitValue(context, node.arguments.back(), std::make_shared<SimpleTypeNode>("string")),
                                        context.Builder.CreateStructGEP(layout, object, 2));
            // value остаётся нулём: сборщик обнулил память, а читать его при ошибке нельзя
        }
        result = object;
        return;
    }

    // Встроенные push(a, x) и pop(a)
    if (!calleeFunc && (node.callee == "push" || node.callee == "pop")) {
        auto arrayType = std::dynamic_pointer_cast<GenericTypeNode>(node.arguments[0]->inferredType);
        llvm::Type* elementType = context.getLLVMType(arrayType->typeParameters[0], context.TheContext);
        node.arguments[0]->accept(*this);
        llvm::Value* array = TypeConversions::loadValueIfPointer(context, getResult());

        llvm::StructType* header = context.getArrayStruct();
        llvm::Value* lengthField = context.Builder.CreateStructGEP(header, array, 1);

        if (node.callee == "push") {
            llvm::Value* value = Arrays::emitValue(context, node.arguments[1], arrayType->typeParameters[0]);
            auto& b = context.Builder;
            auto needed = b.CreateAdd(b.CreateZExt(context.getArrayLength(array), b.getInt64Ty()), b.getInt64(1));
            Arrays::ensureCapacity(context, array, elementType, needed, node.line);

            // Данные могли переехать: адрес берём после reserve
            llvm::Value* length = context.Builder.CreateLoad(context.Builder.getInt32Ty(), lengthField, "length");
            context.Builder.CreateStore(value, context.Builder.CreateGEP(elementType, context.getArrayData(array), length));
            context.Builder.CreateStore(context.Builder.CreateAdd(length, context.Builder.getInt32(1)), lengthField);
            result = nullptr;
            return;
        }

        llvm::Value* length = context.Builder.CreateLoad(context.Builder.getInt32Ty(), lengthField, "length");
        llvm::Function* function = context.Builder.GetInsertBlock()->getParent();
        llvm::BasicBlock* emptyBlock = llvm::BasicBlock::Create(context.TheContext, "pop.empty", function);
        llvm::BasicBlock* okBlock = llvm::BasicBlock::Create(context.TheContext, "pop.ok", function);
        context.Builder.CreateCondBr(context.Builder.CreateICmpEQ(length, context.Builder.getInt32(0)), emptyBlock, okBlock);
        context.Builder.SetInsertPoint(emptyBlock);
        context.emitPanic("pop from an empty array", node.line);

        context.Builder.SetInsertPoint(okBlock);
        llvm::Value* last = context.Builder.CreateSub(length, context.Builder.getInt32(1), "last");
        llvm::Value* slot = context.Builder.CreateGEP(elementType, context.getArrayData(array), last);
        result = TypeConversions::applyCharCast(context, node, context.Builder.CreateLoad(elementType, slot, "popped"));
        // Ссылку из освободившейся ячейки убираем, чтобы сборщик не держал объект
        if (elementType->isPointerTy()) context.Builder.CreateStore(llvm::Constant::getNullValue(elementType), slot);
        context.Builder.CreateStore(last, lengthField);
        return;
    }

    // Встроенные has(m, k) и del(m, k)
    if (!calleeFunc && (node.callee == "has" || node.callee == "del")) {
        node.arguments[0]->accept(*this);
        llvm::Value* map = TypeConversions::loadValueIfPointer(context, getResult());
        llvm::Value* key = Maps::emitKey(context, node.arguments[1], node.arguments[0]->inferredType);
        if (node.callee == "has") {
            result = Maps::emitHas(context, map, key);
        } else {
            Maps::emitDel(context, map, key, node.line);
            result = nullptr;
        }
        return;
    }

    // spawn(f) и wait(t), рантайм в tasks.d. Задача в памяти начинается как result<T>, поэтому wait отдаёт её саму
    if (!calleeFunc && (node.callee == "spawn" || node.callee == "wait")) {
        auto& b = context.Builder;
        auto type = std::dynamic_pointer_cast<GenericTypeNode>(node.inferredType);
        llvm::Value* argument = Arrays::emitValue(context, node.arguments[0], node.arguments[0]->inferredType);
        if (node.callee == "wait") {
            result = b.CreateCall(context.getOrDeclareFunction("ms_wait",
                llvm::FunctionType::get(b.getPtrTy(), {b.getPtrTy()}, false)), {argument}, "task.result");
            // Ждать задачу могут несколько потоков и много раз: каждый получает свою копию, сам объект задачи не выходит наружу
            result = Objects::deepCopy(context, result, type, node.line);
            return;
        }
        // Захваченное задача получает копией
        context.SentFunctions.push_back({argument, node.line, "spawn"});
        argument = Objects::deepCopy(context, argument, node.arguments[0]->inferredType, node.line);

        // Переходник на каждый тип T: зовёт замыкание (closure, panic) и кладёт значение в поле value задачи
        const auto valueType = type->typeParameters[0];
        const std::string thunkName = "__ms_task_thunk." + valueType->toString();
        llvm::Function* thunk = context.TheModule->getFunction(thunkName);
        if (!thunk) {
            thunk = llvm::Function::Create(llvm::FunctionType::get(b.getVoidTy(), {b.getPtrTy(), b.getPtrTy(), b.getPtrTy()}, false),
                llvm::Function::InternalLinkage, thunkName, context.TheModule.get());
            auto savedBlock = b.GetInsertBlock();
            auto savedPoint = b.GetInsertPoint();
            b.SetInsertPoint(llvm::BasicBlock::Create(context.TheContext, "entry", thunk));
            llvm::Value* closure = thunk->getArg(0);
            llvm::Type* returnType = context.getLLVMType(valueType, context.TheContext);
            llvm::Value* target = b.CreateLoad(b.getPtrTy(), closure, "function");
            llvm::Value* value = b.CreateCall(llvm::FunctionType::get(returnType, {b.getPtrTy(), b.getPtrTy()}, false),
                target, {closure, thunk->getArg(2)});
            if (!returnType->isVoidTy()) {
                auto resultType = std::make_shared<GenericTypeNode>("result");
                resultType->typeParameters = {valueType};
                b.CreateStore(value, b.CreateStructGEP(context.getResultStruct(resultType), thunk->getArg(1), 3));
            }
            b.CreateRetVoid();
            b.SetInsertPoint(savedBlock, savedPoint);
        }
        result = b.CreateCall(context.getOrDeclareFunction("ms_spawn",
            llvm::FunctionType::get(b.getPtrTy(), {b.getPtrTy(), b.getPtrTy()}, false)), {thunk, argument}, "task");
        return;
    }

    // chan(n), send, recv, close: рантайм в channels.d. Значение едет в 8-байтовой ячейке, как ключ map
    if (!calleeFunc && (node.callee == "chan" || node.callee == "send" || node.callee == "recv" || node.callee == "close")) {
        auto& b = context.Builder;
        llvm::Value* line = b.getInt32(context.sourceLine(node.line));
        auto declare = [&](const char* name, llvm::Type* ret, std::vector<llvm::Type*> args) {
            return context.getOrDeclareFunction(name, llvm::FunctionType::get(ret, args, false));
        };
        if (node.callee == "chan") {
            llvm::Value* capacity = Arrays::emitValue(context, node.arguments[0], std::make_shared<SimpleTypeNode>("i32"));
            result = context.emitCall(declare("ms_chan_new", b.getPtrTy(), {b.getInt32Ty(), b.getInt32Ty()}), {capacity, line}, "chan");
            return;
        }
        llvm::Value* channel = Arrays::emitValue(context, node.arguments[0], node.arguments[0]->inferredType);
        if (node.callee == "close") {
            context.emitCall(declare("ms_chan_close", b.getVoidTy(), {b.getPtrTy(), b.getInt32Ty()}), {channel, line});
            result = nullptr;
            return;
        }
        auto valueType = std::dynamic_pointer_cast<GenericTypeNode>(node.arguments[0]->inferredType)->typeParameters[0];
        llvm::Type* llvmValueType = context.getLLVMType(valueType, context.TheContext);
        llvm::Value* slot = context.createEntryAlloca(b.getInt64Ty(), "chan.slot");
        if (node.callee == "send") {
            llvm::Value* value = Arrays::emitValue(context, node.arguments[1], valueType);
            b.CreateStore(b.getInt64(0), slot);
            if (auto generic = std::dynamic_pointer_cast<GenericTypeNode>(valueType); generic && generic->baseName == "func")
                context.SentFunctions.push_back({value, node.line, "send"});
            b.CreateStore(value, slot);
            Objects::deepCopySlots(context, {{valueType, slot}}, node.line); // Получатель живёт в другом потоке
            context.emitCall(declare("ms_chan_send", b.getVoidTy(), {b.getPtrTy(), b.getPtrTy(), b.getInt32Ty()}), {channel, slot, line});
            result = nullptr;
            return;
        }
        context.emitCall(declare("ms_chan_recv", b.getVoidTy(), {b.getPtrTy(), b.getPtrTy(), b.getInt32Ty()}), {channel, slot, line});
        result = TypeConversions::applyCharCast(context, node, b.CreateLoad(llvmValueType, slot, "received"));
        return;
    }

    // copy(x) и P(). Функция с таким же именем важнее, семантика решила так же
    if (!calleeFunc && node.callee == "copy") {
        node.arguments[0]->accept(*this);
        result = Objects::emitCopy(context, TypeConversions::loadValueIfPointer(context, getResult()), node.inferredType);
        return;
    }
    if (!calleeFunc && context.Structs.count(node.callee)) {
        result = Objects::emitNew(context, node.callee, node.init);
        // init выбрала семантика
        if (!node.init.empty()) {
            auto init = context.Structs.at(node.callee).methods.find(node.init);
            std::vector<llvm::Value*> arguments{result};
            for (size_t i = 0; i < node.arguments.size(); i++)
                arguments.push_back(Arrays::emitValue(context, node.arguments[i], init->second->parameters[i + 1].first));
            context.emitCall(declareUserFunction(context, *init->second), arguments);
        }
        return;
    }

    // Если не нашли пробуем объявить через TOML
    if (!calleeFunc) {
        std::string TOML_path = loader::findTomlPath();
        if (TOML_path.empty()) {
            LogWarning("Не удалось найти TOML файл для функции " + node.callee);
            result = nullptr;
            return;
        }
        
        calleeFunc = declareFunctionFromTOML(node.callee, context.TheModule.get(), context.TheContext, TOML_path);
    }

    if (!calleeFunc) {
        throw std::runtime_error("Codegen Error: unknown function: " + node.callee);
    }

    if (calleeFunc->arg_size() != node.arguments.size() + (calleeFunc->hasFnAttribute("ms.panic_context") ? 1 : 0)) {
        LogWarning("Неверное количество аргументов для функции " + node.callee);
        result = nullptr;
        return;
    }

    std::vector<llvm::Value*> argsV;
    for (unsigned i = 0, e = node.arguments.size(); i != e; ++i) {
        if (!node.arguments[i]) {
            LogWarning("Пустой узел аргумента для функции " + node.callee);
            result = nullptr;
            return;
        }
        llvm::Value* argVal = nullptr;
        if (Arrays::isLiteral(node.arguments[i])) {
            argVal = Arrays::emitLiteral(context, node.arguments[i], node.arguments[i]->inferredType);
        } else {
            node.arguments[i]->accept(*this);
            argVal = getResult();
        }
        if (!argVal) {
            LogWarning("Не удалось сгенерировать аргумент " + std::to_string(i) + " для функции " + node.callee);
            result = nullptr;
            return;
        }

        // Сначала значение переменной, потом приведение: и то, что выбрала семантика, и к типу параметра
        argVal = TypeConversions::loadValueIfPointer(context, argVal, "arg");
        argVal = TypeConversions::applyImplicitCast(context, argVal, node.arguments[i]->implicitCastTo, "", TypeConversions::isUnsignedNode(node.arguments[i]));
        // Расширение до параметра по знаку значения после каста: u8 200 в u64 это 200, а не -56
        const auto& argument = node.arguments[i];
        const auto finalType = argument->implicitCastTo ? argument->implicitCastTo : argument->inferredType;
        argVal = TypeConversions::convertValueToType(context, argVal, calleeFunc->getFunctionType()->getParamType(i), "",
                                                     finalType && isUnsignedTypeName(finalType->toString()));

        argsV.push_back(argVal);
    }

    llvm::Type* retType = calleeFunc->getReturnType();
    if (retType->isVoidTy()) {
        result = context.emitCall(calleeFunc, argsV);
    } else {
        result = TypeConversions::applyCharCast(context, node, context.emitCall(calleeFunc, argsV, "calltmp"));
    }
}


void ASTGen::visit(ModuleMark &node)
{
    LogWarning("visit для ModuleMark: " + node.moduleName);
    this->currentModuleName = node.moduleName;
    context.LibraryCode = node.foreign;
}

void ASTGen::visit(BinaryOpNode& node) {
    LogWarning("Обработка BinaryOpNode: " + node.op);

    if (!node.left) {
        LogWarning("Ошибка: левый операнд равен nullptr");
        result = nullptr;
        return;
    }
    if (node.overload) { // a + b у структуры: вызов a.op_add(b), его выбрала семантика
        const auto& parameters = node.overload->parameters;
        result = context.emitCall(declareUserFunction(context, *node.overload),
            {Arrays::emitValue(context, node.left, parameters[0].first), Arrays::emitValue(context, node.right, parameters[1].first)});
        return;
    }
    if (node.op == "|>") { // x |> f: семантика уже собрала вызов f(x)
        if (!node.pipe) {
            result = nullptr;
            return;
        }
        // Один снимок входа до любых эффектов справа, включая повторные _.
        llvm::Value* input = nullptr;
        if (!node.pipeBinding.empty()) {
            auto type = node.left->implicitCastTo ? node.left->implicitCastTo : node.left->inferredType;
            input = Arrays::emitValue(context, node.left, type);
            auto slot = context.createEntryAlloca(input->getType(), "pipe.input");
            context.Builder.CreateStore(input, slot);
            context.NamedValues[node.pipeBinding] = slot;
        }
        node.pipe->accept(*this);
        if (!node.pipeBinding.empty()) context.NamedValues.erase(node.pipeBinding);
        if (node.tap) result = input;
        else if (result && node.explicitInput) {
            result = TypeConversions::loadValueIfPointer(context, result);
            result = TypeConversions::applyImplicitCast(context, result, node.pipe->implicitCastTo, "pipe.value", TypeConversions::isUnsignedNode(node.pipe));
        }
        if (result && node.implicitCastTo)
            result = TypeConversions::applyImplicitCast(context, result, node.implicitCastTo, "pipe", TypeConversions::isUnsignedNode(node.tap ? node.left : node.pipe));
        return;
    }
    // a + b + c + ...: одна склейка scat_n вместо цепочки scat с промежуточными строками
    if (node.op == "scat") {
        std::vector<ASTNode*> parts;
        std::function<void(const std::shared_ptr<ASTNode>&)> collect = [&](const std::shared_ptr<ASTNode>& part) {
            auto inner = std::dynamic_pointer_cast<BinaryOpNode>(part);
            if (inner && inner->op == "scat" && !inner->overload && !inner->implicitCastTo) {
                collect(inner->left);
                collect(inner->right);
            } else parts.push_back(part.get());
        };
        collect(node.left);
        collect(node.right);

        if (parts.size() >= 3) {
            auto* ptrType = context.Builder.getPtrTy();
            auto* arrayType = llvm::ArrayType::get(ptrType, parts.size());
            // В entry-блоке: внутри цикла alloca растил бы стек на каждой итерации
            llvm::AllocaInst* slots = context.createEntryAlloca(arrayType, "scat.parts");

            // Целое число в склейке печатается в свою ячейку на стеке, а не в строку из GC:
            // scat_n только копирует байты, ячейку освобождает выход из функции. Иначе nullptr
            auto emitScatNumberPart = [&](ASTNode* part) -> llvm::Value* {
                auto* call = dynamic_cast<CallNode*>(part);
                if (!call || call->arguments.size() != 1) return nullptr;
                const bool isUnsigned = call->callee == "toString_ulong";
                if (!isUnsigned && call->callee != "toString_int" && call->callee != "toString_long") return nullptr;

                const auto& argument = call->arguments[0];
                llvm::Value* value = nullptr;
                if (Arrays::isLiteral(argument)) value = Arrays::emitLiteral(context, argument, argument->inferredType);
                else { argument->accept(*this); value = getResult(); }
                if (!value) return nullptr;
                // Как аргумент toString_*: сначала каст семантики, потом тип параметра, потом i64 для ms_fmt_*
                value = TypeConversions::loadValueIfPointer(context, value, "arg");
                value = TypeConversions::applyImplicitCast(context, value, argument->implicitCastTo, "", TypeConversions::isUnsignedNode(argument));
                const auto finalType = argument->implicitCastTo ? argument->implicitCastTo : argument->inferredType;
                const bool unsignedValue = finalType && isUnsignedTypeName(finalType->toString());
                auto* i64 = context.Builder.getInt64Ty();
                if (call->callee == "toString_int")
                    value = TypeConversions::convertValueToType(context, value, context.Builder.getInt32Ty(), "", unsignedValue);
                value = TypeConversions::convertValueToType(context, value, i64, "", isUnsigned || (unsignedValue && call->callee != "toString_int"));

                // {u64 длина, до 20 цифр со знаком, \0} помещается в 32 байта, выравнивание 8 под длину
                llvm::AllocaInst* slot = context.createEntryAlloca(llvm::ArrayType::get(i64, 4), "scat.num");
                llvm::Function* format = context.getOrDeclareFunction(isUnsigned ? "ms_fmt_ulong" : "ms_fmt_long",
                    llvm::FunctionType::get(ptrType, {ptrType, i64}, false));
                return context.Builder.CreateCall(format, {slot, value}, "scat.digits");
            };
            for (size_t i = 0; i < parts.size(); ++i) { // слева направо: порядок побочных эффектов как у цепочки scat
                llvm::Value* value = emitScatNumberPart(parts[i]);
                if (!value) {
                    parts[i]->accept(*this);
                    value = getResult();
                    if (!value) { result = nullptr; return; }
                    value = TypeConversions::loadValueIfPointer(context, value, "scat.part");
                    if (parts[i]->implicitCastTo)
                        value = TypeConversions::applyImplicitCast(context, value, parts[i]->implicitCastTo, "scat.part");
                }
                context.Builder.CreateStore(value, context.Builder.CreateConstInBoundsGEP2_32(arrayType, slots, 0, i));
            }
            llvm::Function* scatN = context.getOrDeclareFunction("scat_n",
                llvm::FunctionType::get(ptrType, {ptrType, context.Builder.getInt32Ty()}, false));
            result = context.emitCall(scatN, {slots, context.Builder.getInt32(parts.size())}, "concat_result");
            return;
        }
    }
    node.left->accept(*this);
    llvm::Value* left = getResult();
    
    if (!left) {
        LogWarning("Ошибка: не удалось получить значение левого операнда");
        result = nullptr;
        return;
    }

    // and и or не вычисляют правую часть, если ответ уже ясен: j > 0 and a[j - 1] > 0 не должно падать при j == 0
    if (node.op == "and" || node.op == "or") {
        auto toBool = [&](llvm::Value* value, const std::shared_ptr<ASTNode>& operand) {
            value = TypeConversions::loadValueIfPointer(context, value);
            value = TypeConversions::applyImplicitCast(context, value, operand->implicitCastTo);
            if (!value->getType()->isIntegerTy(1))
                value = context.Builder.CreateICmpNE(value, llvm::Constant::getNullValue(value->getType()), "to_bool");
            return value;
        };

        llvm::Value* leftBool = toBool(left, node.left);
        llvm::Function* function = context.Builder.GetInsertBlock()->getParent();
        llvm::BasicBlock* leftBlock = context.Builder.GetInsertBlock();
        llvm::BasicBlock* rightBlock = llvm::BasicBlock::Create(context.TheContext, node.op + ".right", function);
        llvm::BasicBlock* doneBlock = llvm::BasicBlock::Create(context.TheContext, node.op + ".done", function);

        if (node.op == "and") context.Builder.CreateCondBr(leftBool, rightBlock, doneBlock);
        else context.Builder.CreateCondBr(leftBool, doneBlock, rightBlock);

        context.Builder.SetInsertPoint(rightBlock);
        node.right->accept(*this);
        llvm::Value* rightBool = toBool(getResult(), node.right);
        llvm::BasicBlock* rightEnd = context.Builder.GetInsertBlock(); // Правая часть могла создать свои блоки
        context.Builder.CreateBr(doneBlock);

        context.Builder.SetInsertPoint(doneBlock);
        llvm::PHINode* value = context.Builder.CreatePHI(context.Builder.getInt1Ty(), 2, node.op);
        value->addIncoming(context.Builder.getInt1(node.op == "or"), leftBlock);
        value->addIncoming(rightBool, rightEnd);
        result = value;
        return;
    }
  
    if (!node.right) {
        LogWarning("Ошибка: правый операнд равен nullptr");
        result = nullptr;
        return;
    }
    node.right->accept(*this);
    llvm::Value* right = getResult();
    
    if (!right) {
        LogWarning("Ошибка: не удалось получить значение правого операнда");
        result = nullptr;
        return;
    }
    
    result = Expressions::handleBinaryOperation(context, node, left, right);
}

void ASTGen::visit(UnaryOpNode& node) {
    LogWarning("Обработка UnaryOpNode: " + node.op);

    if (!node.operand) {
        LogWarning("Ошибка: операнд равен nullptr");
        result = nullptr;
        return;
    }
    
    node.operand->accept(*this);
    llvm::Value* operand = getResult();
    
    if (!operand) {
        LogWarning("Ошибка: не удалось получить значение операнда");
        result = nullptr;
        return;
    }
    
    result = Expressions::handleUnaryOperation(context, node, operand);
    if (node.op == "try") result = TypeConversions::applyCharCast(context, node, result);
}

void ASTGen::visit(IdentifierNode& node) {
    LogWarning("visit для IdentifierNode: " + node.name);

    // Базовая заглушка: ищем переменную в таблице символов
    if (context.NamedValues.find(node.name) != context.NamedValues.end()) {
        result = TypeConversions::applyCharCast(context, node, context.NamedValues[node.name]);
        LogWarning("Найдена переменная " + node.name);
        return;
    }

    // Функция как значение: её адрес
    if (node.referencedFunction) {
        llvm::Function* function = context.TheModule->getFunction(node.name);
        if (!function) function = declareFunctionFromTOML(node.name, context.TheModule.get(), context.TheContext, loader::findTomlPath());
        if (!function) throw std::runtime_error("Codegen Error: unknown function: " + node.name);
        result = context.functionClosure(function);
        return;
    }

    result = nullptr;
}

void ASTGen::visit(NumberNode& node) {
    LogWarning("visit для NumberNode: " + std::to_string(node.value));

    llvm::Type* targetLLVMType = nullptr;

    if (node.implicitCastTo)
    {
        targetLLVMType = context.getLLVMType(node.implicitCastTo, context.TheContext); 
        if (!targetLLVMType) {
             LogWarning("Не удалось получить целевой тип LLVM из implicitCastTo. Используется i32 по умолчанию.");
             targetLLVMType = llvm::Type::getInt32Ty(context.TheContext);
        }
    }
    else
    {
        targetLLVMType = context.getLLVMType(node.inferredType, context.TheContext);
        LogWarning("Нет типа для неявного приведения. Используется i32 по умолчанию.");
    }

    if (targetLLVMType && targetLLVMType->isIntegerTy()) 
        result = llvm::ConstantInt::get(targetLLVMType, node.value, true);
    else if (targetLLVMType && targetLLVMType->isFloatingPointTy()) 
    {
        LogWarning("Неявное приведение NumberNode к типу с плавающей точкой. Создается ConstantFP.");
        result = llvm::ConstantFP::get(targetLLVMType, static_cast<double>(node.value));
    }
    else {
        // Обработка других типов или если targetLLVMType все еще nullptr
        LogWarning("Неподдерживаемый или неизвестный целевой тип для NumberNode. Используется i32 по умолчанию.");
        targetLLVMType = llvm::Type::getInt32Ty(context.TheContext);
        result = llvm::ConstantInt::get(targetLLVMType, node.value, true);
    }
}

void ASTGen::visit(FloatNumberNode& node) {
    LogWarning("visit для FloatNumberNode: " + std::to_string(node.value));
    // Литерал сразу становится значением нужного типа: 0.1 в f64 точнее, чем float, расширенный потом
    const bool isDouble = !(node.implicitCastTo && node.implicitCastTo->toString() == "float");
    if (!isDouble && std::abs(node.value) > std::numeric_limits<float>::max())
        throw std::runtime_error("Codegen Error: literal does not fit in float, use f64");

    result = llvm::ConstantFP::get(isDouble ? llvm::Type::getDoubleTy(context.TheContext) : llvm::Type::getFloatTy(context.TheContext), node.value);
}

void ASTGen::visit(StringNode& node) {
    LogWarning("visit для StringNode: \"" + node.value + "\"");
    result = context.createString(node.value, "str");
}

void ASTGen::visit(NullNode& node) {
    LogWarning("visit для NullNode");
    result = context.getNullValue();
}

void ASTGen::visit(NoneNode& node) {
    LogWarning("visit для NoneNode");
    result = context.getNoneValue();
}

void ASTGen::visit(KeyValueNode& node) {
    LogWarning("visit не реализован для KeyValueNode");
    result = nullptr;
}

void ASTGen::visit(BreakNode& node) {
    LogWarning("visit для BreakNode");
    llvm::BasicBlock* loopEnd = context.getCurrentLoopEndBlock();
    if (loopEnd) {
        if (!context.Builder.GetInsertBlock()->getTerminator()) {
            context.Builder.CreateBr(loopEnd);
        } else {
            LogWarning("Break statement in a block that is already terminated.");
        }
    }
    result = nullptr; // break не производит значения
}

void ASTGen::visit(ContinueNode& node) {
    LogWarning("visit для ContinueNode");
    llvm::BasicBlock* loopCond = context.getCurrentLoopCondBlock();
    if (loopCond) {
        if (!context.Builder.GetInsertBlock()->getTerminator()) {
            context.Builder.CreateBr(loopCond);
        } else {
            LogWarning("Continue statement in a block that is already terminated.");
        }
    }
    result = nullptr; // continue не производит значения
}

void ASTGen::visit(AccessExpression& node) {
    // Семантика свернула math.f(1) или Xyi.x в голый вызов или переменную без звеньев
    if (!node.nextAccess && node.expression) {
        node.expression->accept(*this);
        return;
    }
    llvm::Type* elementType = nullptr;
    llvm::Value* elementPtr = Arrays::emitElementPtr(context, node, elementType);
    // Метод без результата: p.birthday()
    if (!elementPtr) {
        result = nullptr;
        return;
    }
    result = TypeConversions::applyCharCast(context, node, context.Builder.CreateLoad(elementType, elementPtr, "element"));
}

void ASTGen::visit(ImportNode &node)
{
    /*
    Они уже убраны к хуям собачим из AST перед этапом семантики
            Смысла реализовывать здесь что то нет
    */
}

void ASTGen::visit(NamespaceNode &node)
{
    node.body->accept(*this);
}

void ASTGen::visit(LambdaNode &node)
{
    // Объект замыкания в куче: адрес вынесенной функции и копии захваченных значений на этот момент
    llvm::Function* function = declareUserFunction(context, *node.lifted);
    auto layout = context.getClosureStruct(node.lifted->captures);
    llvm::Value* closure = context.allocateObject(llvm::ConstantExpr::getSizeOf(layout), true, "closure");
    context.Builder.CreateStore(function, closure);
    context.Builder.CreateStore(Objects::closureCopier(context, function, "", node.lifted->captures), context.Builder.CreateStructGEP(layout, closure, 1));
    for (size_t i = 0; i < node.lifted->captures.size(); i++) {
        llvm::Value* value = TypeConversions::loadValueIfPointer(context, context.NamedValues.at(node.lifted->captures[i].second));
        context.Builder.CreateStore(value, context.Builder.CreateStructGEP(layout, closure, i + 2));
    }
    result = closure;
}

// While handling a panic, calls must see a clear flag but keep the stack guard.
static llvm::Value* takePanic(CodeGenContext& context) {
    auto& b = context.Builder;
    auto layout = context.getPanicStruct();
    auto snapshot = b.CreateLoad(layout, context.PanicContext);
    b.CreateStore(b.CreateInsertValue(llvm::Constant::getNullValue(layout),
        b.CreateExtractValue(snapshot, 3), 3), context.PanicContext);
    return snapshot;
}

void ASTGen::visit(AttemptNode& node) {
    if (!node.finallyBody) return emitAttemptHandlers(node);

    auto& b = context.Builder;
    auto function = b.GetInsertBlock()->getParent();
    auto block = [&](const char* name) {
        return llvm::BasicBlock::Create(context.TheContext, name, function);
    };
    auto cleanup = block("finally");
    auto done = block("finally.end");
    auto returnExit = block("finally.return");
    auto panicExit = block("finally.panic");
    auto returnType = function->getReturnType();
    auto returnSlot = returnType->isVoidTy() ? nullptr : context.createEntryAlloca(returnType, "finally.value");
    auto outerReturn = context.pendingReturn;
    auto outerError = context.ResultHandlers.empty() ? nullptr : context.ResultHandlers.back().block;
    auto errorExit = outerError ? block("finally.error") : nullptr;
    auto loopEnd = context.getCurrentLoopEndBlock();
    auto loopCond = context.getCurrentLoopCondBlock();
    auto breakExit = loopEnd ? block("finally.break") : nullptr;
    auto continueExit = loopCond ? block("finally.continue") : nullptr;

    // Local handlers take priority. Exits from those handlers also pass through cleanup.
    context.pendingReturn = {returnExit, returnSlot};
    context.PanicHandlers.push_back(panicExit);
    if (errorExit) context.ResultHandlers.push_back({errorExit, context.ResultHandlers.back().slot});
    if (loopEnd) context.pushLoopContext(continueExit, breakExit);
    emitAttemptHandlers(node);
    if (loopEnd) context.popLoopContext();
    if (errorExit) context.ResultHandlers.pop_back();
    context.PanicHandlers.pop_back();
    context.pendingReturn = outerReturn;

    // Emit the body once. A new transfer inside finally goes straight to the outer scope.
    auto normal = b.GetInsertBlock();
    b.SetInsertPoint(cleanup);
    auto reason = b.CreatePHI(b.getInt32Ty(), 6, "finally.reason");
    std::vector<llvm::BasicBlock*> destinations;
    auto route = [&](llvm::BasicBlock* from, llvm::BasicBlock* to) {
        if (!from) return;
        b.SetInsertPoint(from);
        reason->addIncoming(b.getInt32(destinations.size()), from);
        destinations.push_back(to);
        b.CreateBr(cleanup);
    };
    route(normal, done);
    route(errorExit, outerError);
    route(breakExit, loopEnd);
    route(continueExit, loopCond);

    auto resumeReturn = block("finally.resume.return");
    route(returnExit, resumeReturn);
    b.SetInsertPoint(resumeReturn);
    context.emitReturn(returnSlot ? b.CreateLoad(returnType, returnSlot) : nullptr);

    // Suspend the panic so calls in finally see a clear context with the same stack limit.
    b.SetInsertPoint(panicExit);
    auto layout = context.getPanicStruct();
    auto saved = context.createEntryAlloca(layout, "finally.saved.panic");
    b.CreateStore(takePanic(context), saved);
    auto resumePanic = block("finally.resume.panic");
    route(panicExit, resumePanic);
    b.SetInsertPoint(resumePanic);
    b.CreateStore(b.CreateLoad(layout, saved), context.PanicContext);
    context.propagatePanic();

    b.SetInsertPoint(cleanup);
    auto names = context.NamedValues;
    node.finallyBody->accept(*this);
    context.NamedValues = names;
    if (!b.GetInsertBlock()->getTerminator()) {
        auto dispatch = b.CreateSwitch(reason, done, destinations.size() - 1);
        for (unsigned i = 1; i < destinations.size(); ++i)
            dispatch->addCase(b.getInt32(i), destinations[i]);
    }
    b.SetInsertPoint(done);
    result = nullptr;
}

void ASTGen::emitAttemptHandlers(AttemptNode& node) {
    auto function = context.Builder.GetInsertBlock()->getParent();
    auto merge = llvm::BasicBlock::Create(context.TheContext, "attempt.end", function);
    auto error = node.errorBody ? llvm::BasicBlock::Create(context.TheContext, "attempt.error", function) : nullptr;
    auto panic = node.panicBody ? llvm::BasicBlock::Create(context.TheContext, "attempt.panic", function) : nullptr;
    auto errorSlot = error ? context.createEntryAlloca(context.Builder.getPtrTy(), "attempt.error.value") : nullptr;
    auto names = context.NamedValues;
    if (error) context.ResultHandlers.push_back({error, errorSlot});
    if (panic) context.PanicHandlers.push_back(panic);
    node.body->accept(*this);
    if (!context.Builder.GetInsertBlock()->getTerminator()) context.Builder.CreateBr(merge);
    if (error) context.ResultHandlers.pop_back();
    if (panic) context.PanicHandlers.pop_back();
    context.NamedValues = names;
    if (error) {
        context.Builder.SetInsertPoint(error);
        context.NamedValues[node.errorName] = errorSlot;
        node.errorBody->accept(*this);
        if (!context.Builder.GetInsertBlock()->getTerminator()) context.Builder.CreateBr(merge);
        context.NamedValues = names;
    }
    if (panic) {
        context.Builder.SetInsertPoint(panic);
        auto layout = context.getPanicStruct();
        // Copy before clearing: a retained info value survives later panics and recursion.
        auto info = context.allocateObject(context.Builder.getInt64(context.TheModule->getDataLayout().getTypeAllocSize(layout)), true, "panic.info");
        context.Builder.CreateStore(takePanic(context), info);
        auto slot = context.createEntryAlloca(context.Builder.getPtrTy(), node.panicName);
        context.Builder.CreateStore(info, slot);
        context.NamedValues[node.panicName] = slot;
        node.panicBody->accept(*this);
        if (!context.Builder.GetInsertBlock()->getTerminator()) context.Builder.CreateBr(merge);
        context.NamedValues = names;
    }
    context.Builder.SetInsertPoint(merge);
    result = nullptr;
}
