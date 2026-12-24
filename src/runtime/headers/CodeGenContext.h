#ifndef CODEGENCONTEXT_H // Добавляем include guards
#define CODEGENCONTEXT_H

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Value.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Target/TargetMachine.h>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <memory> 

#include "../../parser/headers/AST.h"


// Как структура лежит в памяти. Поля-объекты и строки это ссылки
struct StructLayout {
    StructNode*                                      node = nullptr;
    llvm::StructType*                                type = nullptr;
    llvm::Function*                                  constructor = nullptr;
    std::map<std::string, unsigned>                  fieldIndex;
    std::map<std::string, unsigned>                  lateFlags;
    std::vector<std::shared_ptr<VariableAssignNode>> fields;
    std::map<std::string, std::shared_ptr<FunctionNode>> methods;
    bool                                             hasReferences = false; // Иначе память без ссылок: сборщику просматривать незачем
    // P(args) с init, который сам сразу присваивает поля: свой конструктор без их значений по умолчанию
    std::map<std::string, llvm::Function*>           initConstructors;  // имя init -> конструктор
    std::map<std::string, std::set<std::string>>    initSkippedFields; // имя init -> поля без значения по умолчанию
};

class CodeGenContext {
public:
    std::unique_ptr<llvm::LLVMContext>   OwnedContext;
    llvm::LLVMContext&                  TheContext; // Контекст LLVM(он отвечает за управление памятью)
    llvm::IRBuilder<>                   Builder; // IRBuilder - это класс, который помогает создавать IR-код
    std::unique_ptr<llvm::Module>       TheModule; // Модуль - это контейнер для IR-кода
    std::map<std::string, llvm::Value*> NamedValues; // Простая таблица символов для переменных/параметров
    std::unordered_map<std::string, llvm::Constant*> stringCache;

    static inline bool                  TestMode = false; // ms test: старт зовёт @test функции вместо main, обычная сборка их выкидывает
    llvm::Function*                     StartFunction = nullptr; // Точка входа программы: инициализирует рантайм и глобальные переменные
    std::shared_ptr<TypeNode>           CurrentReturnType; // Что возвращает функция, которая генерируется сейчас
    std::map<std::string, StructLayout> Structs;
    int                                 CurrentLine = -1; // Строка инструкции, которая генерируется сейчас, для сообщений об ошибках
    bool                                LibraryCode = false; // Генерируется не главный файл (модуль, stdlib): строку паники ставит место вызова в главном файле, в число файл не уместить
    int                                 sourceLine(int line) const; // Номер строки для паники, 0 внутри библиотеки
    // spawn: код задачи не должен трогать изменяемые глобальные, их проверяют по готовому IR (ASTGen, checkSpawnGlobals)
    struct SharedGlobal { std::string name, reason; };
    std::map<llvm::GlobalVariable*, SharedGlobal> SharedGlobals;
    struct SentFunction { llvm::Value* value; int line; std::string how; };
    std::vector<SentFunction> SentFunctions; // значения func, которые уходят в другой поток: spawn или send
    struct ClosureCopier { llvm::Function* copier; llvm::Function* target; std::string name; };
    std::vector<ClosureCopier> ClosureCopiers;

    std::vector<llvm::BasicBlock*> loopEndBlocks;    // Стек для блоков выхода из цикла (для break)
    std::vector<llvm::BasicBlock*> loopCondBlocks;   // Стек для блоков условия цикла (для continue)

    llvm::Function*                     getOrDeclareFunction(const std::string& name, llvm::FunctionType* type);

    llvm::Constant* createString(const std::string& text, const std::string& name = "str");

    static llvm::Type*                  getLLVMType(std::shared_ptr<TypeNode> typeNode, llvm::LLVMContext& ctx);

    std::shared_ptr<TypeNode>           getTypeByASTNode(std::shared_ptr<ASTNode> node);

    llvm::Constant*                     getNoneValue() 
    {
        return llvm::ConstantPointerNull::get(llvm::PointerType::get(llvm::Type::getInt8Ty(TheContext), 0));
    }

    llvm::Constant*                     getNullValue() 
    {
        return llvm::ConstantPointerNull::get(llvm::PointerType::get(llvm::Type::getInt8Ty(TheContext), 0));
    }

    static std::string                  getTypeString(std::shared_ptr<TypeNode> typeNode)
    {
        return typeNode->toString();
    }

    // Память под переменную выделяется в начале функции, а не на каждой итерации цикла
    llvm::AllocaInst*                   createEntryAlloca(llvm::Type* type, const std::string& name)
    {
        llvm::Function* function = Builder.GetInsertBlock()->getParent();
        llvm::IRBuilder<> entryBuilder(&function->getEntryBlock(), function->getEntryBlock().begin());
        return entryBuilder.CreateAlloca(type, nullptr, name);
    }

    void                                pushLoopContext(llvm::BasicBlock* condBlock,llvm::BasicBlock* endBlock) 
    {
        if (condBlock) loopCondBlocks.push_back(condBlock);
        if (endBlock) loopEndBlocks.push_back(endBlock);
    }

    void                                popLoopContext() 
    {
        if (!loopCondBlocks.empty()) loopCondBlocks.pop_back();
        if (!loopEndBlocks.empty()) loopEndBlocks.pop_back();
    }

    llvm::BasicBlock*                   getCurrentLoopEndBlock() const 
    {
        if (loopEndBlocks.empty()) return nullptr;
        return loopEndBlocks.back();
    }

    llvm::BasicBlock*                   getCurrentLoopCondBlock() const 
    {
        if (loopCondBlocks.empty()) return nullptr;
        return loopCondBlocks.back();
    }

    // Останавливает программу с ошибкой выполнения. После этого текущий блок завершён
    void                                emitPanic(const std::string& message, int line);

    // Имя функции, с которой начинается программа: помеченная @entry или main
    static std::string                  findEntryName(const ProgramNode& program);

    struct ResultHandler { llvm::BasicBlock* block; llvm::Value* slot; };
    std::vector<ResultHandler> ResultHandlers;
    struct ReturnHandler { llvm::BasicBlock* block; llvm::Value* slot; };
    ReturnHandler pendingReturn{};
    llvm::Value* emitReturn(llvm::Value* value = nullptr);
    std::vector<llvm::BasicBlock*> PanicHandlers;
    llvm::Value* PanicContext = nullptr;
    llvm::StructType* getPanicStruct();
    llvm::Value* emitCall(llvm::Function* function, std::vector<llvm::Value*> arguments = {}, const std::string& name = "");
    void checkPanic();
    void propagatePanic();
    // Значение func<> это объект {адрес функции, захваченное...}, функция получает его перед контекстом паники
    llvm::StructType* getClosureStruct(const std::vector<std::pair<std::shared_ptr<TypeNode>, std::string>>& captures);
    llvm::Value* functionClosure(llvm::Function* function);

    void LogError(const std::string& message);
    void LogWarning(const std::string& message);

    // Массив это объект в куче: заголовок { ptr data, i32 length, i32 capacity } и отдельный блок данных.
    // Переменная хранит ссылку на заголовок, тип элементов известен только из типов в AST
    llvm::StructType*                   getArrayStruct();
    // result<T> в памяти: { i8 ok, i32 code, ptr error, T value }, у result<void> без value
    llvm::StructType*                   getResultStruct(const std::shared_ptr<TypeNode>& resultType);
    // Память без ссылок сборщик не просматривает и не обнуляет: вызывающий заполняет её сам
    llvm::Value*                        allocateObject(llvm::Value* bytes, bool hasReferences, const std::string& name);
    llvm::Value*                        createArray(llvm::Type* elementType, llvm::Value* size);
    llvm::Value*                        getArrayData(llvm::Value* array);
    llvm::Value*                        getArrayLength(llvm::Value* array);
    llvm::Value*                        getStringLength(llvm::Value* text);
    llvm::Value*                        getStringElementPtr(llvm::Value* text, llvm::Value* wideIndex, int line);
    // Адрес элемента с проверкой границ, line для сообщения об ошибке
    llvm::Value*                        getArrayElementPtr(llvm::Value* array, llvm::Type* elementType, llvm::Value* index, int line);

    void checkIndex(llvm::Value* wideIndex, llvm::Value* length, int line);

    CodeGenContext(const std::string& moduleName = "ms_module", llvm::LLVMContext* externalContext = nullptr)
        : OwnedContext(externalContext ? nullptr : std::make_unique<llvm::LLVMContext>()),
          TheContext(externalContext ? *externalContext : *OwnedContext), Builder(TheContext) {
        TheModule = std::make_unique<llvm::Module>(moduleName, TheContext); // Создаем новый модуль
        // Раскладку нужно поставить до первого getTypeAllocSize: пустая строка в модуле —
        // это не "раскладка текущей машины", а встроенная по умолчанию (i64 выровнен по 4)
        TheModule->setTargetTriple(targetMachine().getTargetTriple());
        TheModule->setDataLayout(targetMachine().createDataLayout());
    }

    // Одна машина цели на весь процесс: по ней считаются размеры типов в кодгене,
    // её же получает оптимизатор (стоимость инструкций, векторизация) и выпуск объектного файла в compile.cpp.
    // CPU обобщённый, как у gcc/clang по умолчанию, чтобы собранный файл запускался не только здесь
    static llvm::TargetMachine&         targetMachine();
};

#endif // CODEGENCONTEXT_H