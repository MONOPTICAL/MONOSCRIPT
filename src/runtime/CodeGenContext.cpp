#include "headers/CodeGenContext.h"
#include "headers/CodeGenHandlers.h"
#include "../errors/headers/ErrorEngine.h"
#include <iostream>
#include <cstdlib>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/TargetParser/Host.h>
#include <llvm/TargetParser/Triple.h>

llvm::TargetMachine& CodeGenContext::targetMachine() {
    static std::unique_ptr<llvm::TargetMachine> machine = [] {
        llvm::InitializeNativeTarget();
        llvm::InitializeNativeTargetAsmPrinter();
        llvm::InitializeNativeTargetAsmParser();

        const llvm::Triple triple(llvm::sys::getDefaultTargetTriple());
        std::string error;
        const llvm::Target* target = llvm::TargetRegistry::lookupTarget(triple, error);
        if (!target) {
            std::cerr << "No LLVM target for " << triple.str() << ": " << error << std::endl;
            std::exit(1);
        }
        return std::unique_ptr<llvm::TargetMachine>(target->createTargetMachine(
            triple, "generic", "", llvm::TargetOptions(), llvm::Reloc::PIC_));
    }();
    return *machine;
}

// Получает или объявляет функцию в модуле, если она ещё не существует
llvm::Function* CodeGenContext::getOrDeclareFunction(const std::string& name, llvm::FunctionType* type) {
    llvm::Function* func = TheModule->getFunction(name); // Получаем функцию с модуля
    if (!func) // Проверяем существует ли уже эта самая функция
    { // Если функция не найдена в модуле, создаём её 
        const bool checked = name == "ms_array_ensure" || name == "ms_array_make" || name == "ms_array_resize" ||
            name == "ms_panic_index" || name == "ms_panic_result" ||
            name == "ms_map_get" || name == "ms_map_del" || name == "ms_map_next" || name == "scat_n" ||
            name == "ms_chan_new" || name == "ms_chan_send" || name == "ms_chan_recv" || name == "ms_chan_close" ||
            name == "ms_copy_finish";
            
        // Если функция является одной из проверяемых, добавляем дополнительный аргумент для контекста паники
        if (checked) {
            // Копируем все аргументы существующего типа функции в новый вектор
            std::vector<llvm::Type*> args(type->params().begin(), type->params().end());
            // Втюхиваем дополнительный аргумент для контекста паники
            args.push_back(Builder.getPtrTy());
            // Создаём новый тип функции с дополнительным аргументом
            type = llvm::FunctionType::get(type->getReturnType(), args, false);
        }
        // Создаём функцию в модуле
        func = llvm::Function::Create(type, llvm::Function::ExternalLinkage, name, TheModule.get());
        // Если функция была успешно создана, добавляем атрибут для проверяемых функций
        if (checked) func->addFnAttr("ms.panic_context");
    }
    return func;
}

llvm::Type* CodeGenContext::getLLVMType(std::shared_ptr<TypeNode> typeNode, llvm::LLVMContext& ctx) {
    // TODO: Реализовать хуйню для сложных типов как array<array<array<i16>>>

    if (auto simpleType = std::dynamic_pointer_cast<SimpleTypeNode>(typeNode)) {
        if (simpleType->name == "i1") return llvm::Type::getInt1Ty(ctx); // bool
        if (simpleType->name == "i8") return llvm::Type::getInt8Ty(ctx); // 8-битное целое
        if (simpleType->name == "i16") return llvm::Type::getInt16Ty(ctx); // 16-битное целое
        if (simpleType->name == "i32") return llvm::Type::getInt32Ty(ctx); // 32-битное целое
        if (simpleType->name == "i64") return llvm::Type::getInt64Ty(ctx); // 64-битное целое
        if (enumTypeNames().count(simpleType->name)) return llvm::Type::getInt32Ty(ctx); // enum это i32
        // Без знака те же биты: знак выбирают инструкции (udiv, icmp ult, lshr, zext)
        if (simpleType->name == "u8") return llvm::Type::getInt8Ty(ctx);
        if (simpleType->name == "u16") return llvm::Type::getInt16Ty(ctx);
        if (simpleType->name == "u32") return llvm::Type::getInt32Ty(ctx);
        if (simpleType->name == "u64") return llvm::Type::getInt64Ty(ctx);
        if (simpleType->name == "float") return llvm::Type::getFloatTy(ctx); // 32-битное число с плавающей точкой
        if (simpleType->name == "f64") return llvm::Type::getDoubleTy(ctx); // 64-битное число с плавающей точкой
        if (simpleType->name == "char") return llvm::Type::getInt8Ty(ctx); // символ
        if (simpleType->name == "string") return llvm::PointerType::get(llvm::Type::getInt8Ty(ctx), 0); // Строки как char*
        if (simpleType->name == "void") return llvm::Type::getVoidTy(ctx); // пустой тип
        if (simpleType->name == "null") return llvm::PointerType::get(llvm::Type::getInt8Ty(ctx), 0); // null как указатель на i8
        if (simpleType->name == "auto") return llvm::PointerType::get(llvm::Type::getInt8Ty(ctx), 0); // auto как указатель на i8
    }
    else if (auto genericType = std::dynamic_pointer_cast<GenericTypeNode>(typeNode)) {
        // Коллекции это объекты в куче, переменная хранит на них ссылку
        return llvm::PointerType::getUnqual(ctx);
    }
    
    return llvm::PointerType::getUnqual(ctx); // По умолчанию возвращаем указатель на i8 для неизвестных типов
}

// Получает тип по AST-узлу, используемый для инференса типов переменных и выражений
std::shared_ptr<TypeNode> CodeGenContext::getTypeByASTNode(std::shared_ptr<ASTNode> node) {
    if (auto typeNode = std::dynamic_pointer_cast<TypeNode>(node)) {
        return typeNode;
    }
    else if (auto numberNode = std::dynamic_pointer_cast<NumberNode>(node)) {
        return std::make_shared<SimpleTypeNode>(numberNode->type->toString());
    }
    else if (auto stringNode = std::dynamic_pointer_cast<StringNode>(node)) {
        return std::make_shared<SimpleTypeNode>("string");
    }
    else if (auto floatNode = std::dynamic_pointer_cast<FloatNumberNode>(node)) {
        return std::make_shared<SimpleTypeNode>("float");
    }
    else if (auto nullNode = std::dynamic_pointer_cast<NullNode>(node)) {
        return std::make_shared<SimpleTypeNode>("null");
    }
    throw std::runtime_error("Unknown ASTNode type for type inference : " + std::to_string(node->line) + ":" + std::to_string(node->column));
}

llvm::StructType* CodeGenContext::getArrayStruct() {
    if (llvm::StructType* existing = llvm::StructType::getTypeByName(TheContext, "ms_array"))
        return existing;

    return llvm::StructType::create(
        TheContext,
        {
            llvm::PointerType::get(TheContext, 0), // data
            llvm::Type::getInt32Ty(TheContext),    // length
            llvm::Type::getInt32Ty(TheContext)     // capacity
        },
        "ms_array"
    );
}

llvm::StructType* CodeGenContext::getResultStruct(const std::shared_ptr<TypeNode>& resultType) {
    std::vector<llvm::Type*> fields = {Builder.getInt8Ty(), Builder.getInt32Ty(), Builder.getPtrTy()};
    auto generic = std::dynamic_pointer_cast<GenericTypeNode>(resultType);
    if (generic && !generic->typeParameters.empty() && generic->typeParameters[0]->toString() != "void")
        fields.push_back(getLLVMType(generic->typeParameters[0], TheContext));
    return llvm::StructType::get(TheContext, fields);
}

llvm::Value* CodeGenContext::allocateObject(llvm::Value* bytes, bool hasReferences, const std::string& name) {
    llvm::FunctionType* allocType = llvm::FunctionType::get(
        llvm::PointerType::get(TheContext, 0), {llvm::Type::getInt64Ty(TheContext)}, false);
    // ms_alloc: мелкие объекты из своих списков свободных блоков (abi.d), крупные через GC_malloc
    return Builder.CreateCall(getOrDeclareFunction(hasReferences ? "ms_alloc" : "ms_alloc_atomic", allocType), {bytes}, name);
}

llvm::Value* CodeGenContext::createArray(llvm::Type* elementType, llvm::Value* size) {
    llvm::StructType* arrayStruct = getArrayStruct(); // Получаем LLVM'овское описание структуры массива
                                                      // array = {ptr, i32, i32} - data, length, capacity
    const llvm::DataLayout& layout = TheModule->getDataLayout();
    // Это справочник для llvm как ложаться типы в памяти, о их размерах и выравнивании
    // Сам он не подбирается: его ставит конструктор CodeGenContext из targetMachine()

    const uint64_t headerBytes = layout.getTypeAllocSize(arrayStruct);
    const uint64_t elementBytes = layout.getTypeAllocSize(elementType);
    auto* constSize = llvm::dyn_cast<llvm::ConstantInt>(size);

    // Маленький массив одним блоком: данные сразу за заголовком, data указывает внутрь блока.
    // Пустой [] получает место под первые элементы (до 16 байт), литерал — ровно под свои.
    // Вырастет — ms_array_ensure переселит данные в отдельный блок, как раньше.
    // Большие литералы без ссылок остаются отдельным atomic-блоком: сборщику незачем их просматривать
    constexpr uint64_t INLINE_EMPTY_BYTES = 16;
    constexpr uint64_t INLINE_LITERAL_BYTES = 64;
    if (constSize && elementBytes > 0) {
        const uint64_t count = constSize->getZExtValue();
        const uint64_t capacity = count == 0 ? INLINE_EMPTY_BYTES / elementBytes : count;
        const uint64_t dataBytes = capacity * elementBytes;
        if (capacity > 0 && (count == 0 || elementType->isPointerTy() || dataBytes <= INLINE_LITERAL_BYTES)) {
            llvm::Value* block = allocateObject(Builder.getInt64(headerBytes + dataBytes), true, "array");
            llvm::Value* inlineData = Builder.CreateConstInBoundsGEP1_64(Builder.getInt8Ty(), block, headerBytes, "array_inline");
            Builder.CreateStore(inlineData, Builder.CreateStructGEP(arrayStruct, block, 0));
            Builder.CreateStore(size, Builder.CreateStructGEP(arrayStruct, block, 1));
            Builder.CreateStore(Builder.getInt32(capacity), Builder.CreateStructGEP(arrayStruct, block, 2));
            return block;
        }
    }

    // В заголовке лежит ссылка на {ptr, i32, i32} - data, length, capacity
    llvm::Value* header = allocateObject(Builder.getInt64(headerBytes), true, "array");

    llvm::Value* data;
    if (constSize && constSize->isZero()) {
        // Если размер массива равен нулю, то и нехуй выделять память для data
        data = llvm::ConstantPointerNull::get(llvm::PointerType::get(TheContext, 0));
    } else {
        llvm::Value* bytes = Builder.CreateMul(
            Builder.CreateZExt(size, Builder.getInt64Ty()),
            Builder.getInt64(layout.getTypeAllocSize(elementType)), "array_bytes");
        data = allocateObject(bytes, elementType->isPointerTy(), "array_data");
    }
                                                                        // elementType->isPointerTy() - говорит, содержит ли элемент указатель, чтобы GC мог правильно обрабатывать память
                                                                                         // "array_data" - имя для temp в котором будет храниться указатель на data массива
    Builder.CreateStore(data, Builder.CreateStructGEP(arrayStruct, header, 0)); // Сохраняем указатель на data в структуре массива
    Builder.CreateStore(size, Builder.CreateStructGEP(arrayStruct, header, 1)); // Сохраняем длину массива
    Builder.CreateStore(size, Builder.CreateStructGEP(arrayStruct, header, 2)); // Сохраняем capacity массива
    return header;
}
// Пиздит с {ptr data ,i32 size ,i32 capacity} data
llvm::Value* CodeGenContext::getArrayData(llvm::Value* array) {
    llvm::Value* field = Builder.CreateStructGEP(getArrayStruct(), array, 0);
    return Builder.CreateLoad(llvm::PointerType::get(TheContext, 0), field, "array_data");
}

// Пиздит с {ptr data ,i32 size ,i32 capacity} size
llvm::Value* CodeGenContext::getArrayLength(llvm::Value* array) {
    llvm::Value* field = Builder.CreateStructGEP(getArrayStruct(), array, 1);
    return Builder.CreateLoad(llvm::Type::getInt32Ty(TheContext), field, "array_len");
}

// Для массивов и строк индекс уже расширен до i64, длина в языке имеет тип i32.
// Беззнаковое сравнение отсекает и отрицательные индексы.
void CodeGenContext::checkIndex(llvm::Value* wideIndex, llvm::Value* length, int line) {
    auto* function = Builder.GetInsertBlock()->getParent();
    auto* failBlock = llvm::BasicBlock::Create(TheContext, "bounds.fail", function);
    auto* okBlock = llvm::BasicBlock::Create(TheContext, "bounds.ok", function);
    auto* limit = Builder.CreateZExt(length, Builder.getInt64Ty());
    Builder.CreateCondBr(Builder.CreateICmpUGE(wideIndex, limit), failBlock, okBlock);

    Builder.SetInsertPoint(failBlock);
    auto* panic = getOrDeclareFunction("ms_panic_index", llvm::FunctionType::get(Builder.getVoidTy(),
        {Builder.getInt64Ty(), Builder.getInt32Ty(), Builder.getInt32Ty()}, false));
    Builder.CreateCall(panic, {wideIndex, length, Builder.getInt32(sourceLine(line)), PanicContext});
    propagatePanic();
    Builder.SetInsertPoint(okBlock);
}

llvm::Value* CodeGenContext::getArrayElementPtr(llvm::Value* array, llvm::Type* elementType, llvm::Value* index, int line) {
    auto* wideIndex = index->getType()->isIntegerTy(1)
        ? Builder.CreateZExt(index, Builder.getInt64Ty(), "index")
        : Builder.CreateSExt(index, Builder.getInt64Ty(), "index");
    checkIndex(wideIndex, getArrayLength(array), line);
    return Builder.CreateGEP(elementType, getArrayData(array), wideIndex, "element_ptr");
}

llvm::Value* CodeGenContext::getStringLength(llvm::Value* text) {
    // createString и newString возвращают адрес первого байта сразу после заголовка u64.
    auto* header = Builder.CreateConstGEP1_64(Builder.getInt64Ty(), text, -1, "string.header");
    auto* length = Builder.CreateLoad(Builder.getInt64Ty(), header, "string.bytes");
    return Builder.CreateTrunc(length, Builder.getInt32Ty(), "string.length");
}

llvm::Value* CodeGenContext::getStringElementPtr(llvm::Value* text, llvm::Value* wideIndex, int line) {
    checkIndex(wideIndex, getStringLength(text), line);
    return Builder.CreateGEP(Builder.getInt8Ty(), text, wideIndex, "char_ptr");
}

// Вызывает панику
void CodeGenContext::emitPanic(const std::string& message, int line) {
    // Создаём или получаем объявление функции void ms_raise(const char* message, int line, MsPanicContext* panic)
    auto raise = getOrDeclareFunction("ms_raise", llvm::FunctionType::get(
        Builder.getVoidTy(), // void
        {
            Builder.getPtrTy(), // const char* message
            Builder.getInt32Ty(), // int line
            Builder.getPtrTy()}, // MsPanicContext* panic
            false // а вот это означает, что функция не принимает переменное число аргументов
        ));

    // Вызываем функцию ms_raise с переданными аргументами
    Builder.CreateCall(raise, {createString(message),
        Builder.getInt32(sourceLine(line)), PanicContext});
    propagatePanic();
}

// Возвращает тип структуры паники
int CodeGenContext::sourceLine(int line) const {
    return LibraryCode ? 0 : ErrorEngine::getInstance().displayLine(line);
}

llvm::StructType* CodeGenContext::getPanicStruct() {
    return llvm::StructType::get(TheContext, {Builder.getInt8Ty(), Builder.getInt32Ty(), Builder.getPtrTy(), Builder.getPtrTy()});
}

llvm::Value* CodeGenContext::emitReturn(llvm::Value* value) {
    if (pendingReturn.block) {
        if (value) Builder.CreateStore(value, pendingReturn.slot);
        return Builder.CreateBr(pendingReturn.block);
    }
    if (value) return Builder.CreateRet(value);
    return Builder.CreateRetVoid();
}

void CodeGenContext::propagatePanic() {
    if (!PanicHandlers.empty()) { // attempt создаёт panic handler и если он есть значит вызов был внутри attempt
        Builder.CreateBr(PanicHandlers.back()); // Переходим в panic info
        return;
    }
    // Если обработчика нет, значит паника произошла вне attempt, нужно завершить функцию
    auto function = Builder.GetInsertBlock()->getParent();
    if (function->hasFnAttribute("ms.panic_context")) {
        // Каждая функция в языке имеет атрибут "ms.panic_context"
        // Если тип возвращаемого значения void, просто возвращаемся, иначе возвращаем null значение
        if (function->getReturnType()->isVoidTy()) Builder.CreateRetVoid(); 
        else Builder.CreateRet(llvm::Constant::getNullValue(function->getReturnType()));
        return;
    }

    // А если мы оказываемся тут значит мы в @__ms_user_main и бежать особо некуда, так что просто вызываем функцию ms_panic и крашаем всё к хуям собачийм
    auto layout = getPanicStruct(); // Получаем структуру паники
    auto message = Builder.CreateLoad(Builder.getPtrTy(), Builder.CreateStructGEP(layout, PanicContext, 2)); // Берём сообщение из структуры паники
    auto line = Builder.CreateLoad(Builder.getInt32Ty(), Builder.CreateStructGEP(layout, PanicContext, 1)); // Берём номер строки из структуры паники
    auto fatal = getOrDeclareFunction("ms_panic", llvm::FunctionType::get(Builder.getVoidTy(),
        {Builder.getPtrTy(), Builder.getInt32Ty()}, false)); // Вызываем функцию ms_panic с сообщением и номером строки
    fatal->setDoesNotReturn(); // Указываем, что функция не возвращает управление
    Builder.CreateCall(fatal, {message, line}); // Вызываем функцию ms_panic с сообщением и номером строки
    Builder.CreateUnreachable(); // Указываем, что этот блок кода недостижим после вызова ms_panic
}

// Проверяем, произошла ли паника, и если да, обрабатываем её
void CodeGenContext::checkPanic() {
    auto function = Builder.GetInsertBlock()->getParent(); // Получаем текущую функцию
    auto fail = llvm::BasicBlock::Create(TheContext, "panic.propagate", function); // Блок для обработки паники
    auto ok = llvm::BasicBlock::Create(TheContext, "panic.clear", function); // Блок для продолжения выполнения, если паники нет
    auto flag = Builder.CreateLoad(Builder.getInt8Ty(), Builder.CreateStructGEP(getPanicStruct(), PanicContext, 0)); // Загружаем флаг паники
    Builder.CreateCondBr(Builder.CreateICmpNE(flag, Builder.getInt8(0)), fail, ok); // Если флаг не равен 0, переходим в блок fail, иначе в ok
    Builder.SetInsertPoint(fail);
    auto lineSlot = Builder.CreateStructGEP(getPanicStruct(), PanicContext, 1); // Получаем указатель на поле с номером строки
    auto line = Builder.CreateLoad(Builder.getInt32Ty(), lineSlot); // Загружаем номер строки
    Builder.CreateStore(Builder.CreateSelect(Builder.CreateICmpEQ(line, Builder.getInt32(0)),
        Builder.getInt32(sourceLine(CurrentLine)), line), lineSlot); // Если номер строки равен 0, подставляем текущую строку, иначе оставляем как есть
    propagatePanic();
    Builder.SetInsertPoint(ok); // Продолажаем читать программу в блоке ok, если паники нетx`
}

// 
llvm::Value* CodeGenContext::emitCall(llvm::Function* function, std::vector<llvm::Value*> arguments, const std::string& name) {
    const bool checked = function->hasFnAttribute("ms.panic_context"); // Если в функции есть ms.panic_context {bool pending, int line, char* message, ptr stackLimit}
    if (checked) arguments.push_back(PanicContext); // То добавляем контекст паники в аргументы функции
    auto value = Builder.CreateCall(function, arguments, function->getReturnType()->isVoidTy() ? "" : name); // Зовём функцию с аргументами
    if (checked) checkPanic(); // Если функция использует контекст паники, проверяем его после вызова функции
    return value;
}

llvm::StructType* CodeGenContext::getClosureStruct(const std::vector<std::pair<std::shared_ptr<TypeNode>, std::string>>& captures) {
    // Адрес функции и копировщик: он нужен, когда значение func уходит в другой поток (Objects::closureCopier)
    std::vector<llvm::Type*> fields = {Builder.getPtrTy(), Builder.getPtrTy()};
    for (const auto& capture : captures) fields.push_back(getLLVMType(capture.first, TheContext));
    return llvm::StructType::get(TheContext, fields);
}

// Функция по имени как значение func<>: объект замыкания без захваченного.
// Адаптер принимает объект и контекст паники, как лямбда, и зовёт функцию в её собственном соглашении
llvm::Value* CodeGenContext::functionClosure(llvm::Function* function) {
    auto layout = getClosureStruct({});
    // shortcut: объект создаётся в куче при каждом упоминании, глобальную константу loadValueIfPointer загрузил бы как переменную
    auto closureOf = [&](llvm::Function* adapter) {
        llvm::Value* closure = allocateObject(llvm::ConstantExpr::getSizeOf(layout), true, "closure");
        Builder.CreateStore(adapter, closure);
        Builder.CreateStore(Objects::closureCopier(*this, adapter, function->getName().str(), {}), Builder.CreateStructGEP(layout, closure, 1));
        return closure;
    };
    if (auto existing = TheModule->getFunction("__ms_adapter_" + function->getName().str())) return closureOf(existing);
    const bool checked = function->hasFnAttribute("ms.panic_context");
    std::vector<llvm::Type*> types(function->getFunctionType()->params().begin(), function->getFunctionType()->params().end());
    if (checked) types.pop_back(); // контекст паники добавим сами в конец
    const size_t userArguments = types.size();
    types.push_back(Builder.getPtrTy()); // объект замыкания
    types.push_back(Builder.getPtrTy()); // контекст паники
    auto adapter = llvm::Function::Create(llvm::FunctionType::get(function->getReturnType(), types, false),
        llvm::Function::PrivateLinkage, "__ms_adapter_" + function->getName().str(), TheModule.get());
    adapter->addFnAttr("ms.panic_context");
    llvm::IRBuilder<> builder(llvm::BasicBlock::Create(TheContext, "entry", adapter));
    std::vector<llvm::Value*> args;
    for (size_t i = 0; i < userArguments; ++i) args.push_back(adapter->getArg(i));
    if (checked) args.push_back(adapter->getArg(userArguments + 1));
    auto value = builder.CreateCall(function, args);
    if (function->getReturnType()->isVoidTy()) builder.CreateRetVoid(); else builder.CreateRet(value);

    return closureOf(adapter);
}

std::string CodeGenContext::findEntryName(const ProgramNode& program) {
    std::string entryName = "main";
    for (const auto& node : program.body) {
        if (auto func = std::dynamic_pointer_cast<FunctionNode>(node)) {
            for (const auto& label : func->labels) {
                if (label == "@entry") {
                    entryName = func->name;
                    break;
                }
            }
        }
    }
    return entryName;
}

void CodeGenContext::LogError(const std::string &message)
{
    std::cerr << "Error: " << message << std::endl;
    exit(1);
}

void CodeGenContext::LogWarning(const std::string &message)
{
#if DEBUG
    std::cerr << "Warning: " << message << std::endl;
#endif
}

llvm::Constant* CodeGenContext::createString(const std::string& text, const std::string& name) {
    // TODO: Дедупликация строк существует("stack overflow" к примеру), надо чисто добавить кэш и заебашить Constant*
    // Первым делом проверяю, что строка не содержит NUL-байт, потому что она может сломать некоторын функции как strlen, strcmp и т.д
    if (text.find('\0') != std::string::npos)
        throw std::runtime_error("Strings cannot contain a NUL byte");

    if (auto it = stringCache.find(text); it != stringCache.end())
        return it->second;

    // Создаю LLVM-константу для строки, которая хранит длину и данные строки в формате C ABI
    auto bytes = llvm::ConstantDataArray::getString(TheContext, text, true);


    // Создаю анонимную структуру, которая содержит длину строки и массив байтов с её содержимым
    auto value = llvm::ConstantStruct::getAnon({Builder.getInt64(text.size()), bytes});
    // ┌──────────────┬───┬───┬───┬───┬────┐  
    // │ i64 len = 4  │ t │ e │ x │ t │ \0 │
    // └──────────────┴───┴───┴───┴───┴────┘
    
    // Любая строка это глобальная констанат, чтобы её можно было юзать безопастно
    // @str = private constant { i64, [15 x i8] } { i64 14, [15 x i8] c"stack overflow\00" }, align 8

    auto global = new llvm::GlobalVariable(*TheModule, value->getType(), true,
        llvm::GlobalValue::PrivateLinkage, value, name);

    // Выравнивание глобальной переменной на 8 байт, чтобы C ABI не быковал
    global->setAlignment(llvm::Align(8));

    // Устанавливаю unnamed_addr, чтобы LLVM мог оптимизировать одинаковые строки
    global->setUnnamedAddr(llvm::GlobalValue::UnnamedAddr::Global);

    llvm::Constant* indices[] = {Builder.getInt32(0), Builder.getInt32(1), Builder.getInt32(0)};
    auto ptr = llvm::ConstantExpr::getInBoundsGetElementPtr(value->getType(), global, indices);

    stringCache.emplace(text, ptr);

    // Получаю указатель на массив байтов внутри структуры, чтобы его можно было использовать как C-строку
    return ptr;
}
