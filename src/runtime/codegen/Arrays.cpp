#include "../headers/CodeGenHandlers.h"
#include "../headers/ASTVisitors.h"
#include "../../errors/headers/ErrorEngine.h"

llvm::Function* declareUserFunction(CodeGenContext& context, FunctionNode& node);

namespace Arrays
{
    llvm::Value* emitClosureCall(CodeGenContext& context, llvm::Value* closure, const std::shared_ptr<TypeNode>& funcType,
                                 const std::vector<std::shared_ptr<ASTNode>>& arguments)
    {
        auto type = std::dynamic_pointer_cast<GenericTypeNode>(funcType);
        std::vector<llvm::Type*> parameterTypes;
        std::vector<llvm::Value*> values;
        for (size_t i = 0; i + 1 < type->typeParameters.size(); i++) {
            parameterTypes.push_back(context.getLLVMType(type->typeParameters[i], context.TheContext));
            values.push_back(emitValue(context, arguments[i], type->typeParameters[i]));
        }
        llvm::Type* returnType = context.getLLVMType(type->typeParameters.back(), context.TheContext);
        // Сам объект замыкания идёт функции скрытым аргументом перед контекстом паники
        llvm::Value* target = context.Builder.CreateLoad(context.Builder.getPtrTy(), closure, "function");
        parameterTypes.push_back(context.Builder.getPtrTy());
        values.push_back(closure);
        parameterTypes.push_back(context.Builder.getPtrTy());
        values.push_back(context.PanicContext);
        llvm::Value* call = context.Builder.CreateCall(llvm::FunctionType::get(returnType, parameterTypes, false), target, values);
        context.checkPanic();
        return returnType->isVoidTy() ? nullptr : call;
    }

    bool isLiteral(const std::shared_ptr<ASTNode>& expression)
    {
        if (std::dynamic_pointer_cast<BlockNode>(expression)) return true;
        auto none = std::dynamic_pointer_cast<NoneNode>(expression);
        return none && none->isEmptyLiteral;
    }

    // Значение выражения, приведённое к нужному типу
    llvm::Value* emitValue(CodeGenContext& context, const std::shared_ptr<ASTNode>& expression, const std::shared_ptr<TypeNode>& type)
    {
        if (isLiteral(expression))
            return emitLiteral(context, expression, type);

        ASTGen codeGen(context);
        expression->accept(codeGen);
        llvm::Value* value = codeGen.getResult();
        if (!value)
            throw std::runtime_error("Codegen Error: could not generate a collection element");

        value = TypeConversions::loadValueIfPointer(context, value);
        value = TypeConversions::applyImplicitCast(context, value, expression->implicitCastTo, "", TypeConversions::isUnsignedNode(expression));
        return TypeConversions::convertNodeValue(context, value, context.getLLVMType(type, context.TheContext), expression, type);
    }

    llvm::Value* emitLiteral(CodeGenContext& context, const std::shared_ptr<ASTNode>& literal, const std::shared_ptr<TypeNode>& arrayType)
    {
        if (Maps::isMap(arrayType))
            return Maps::emitLiteral(context, literal, arrayType);

        auto generic = std::dynamic_pointer_cast<GenericTypeNode>(arrayType);
        if (!generic || generic->baseName != "array")
            throw std::runtime_error("Codegen Error: array literal for type " + (arrayType ? arrayType->toString() : std::string("?")));

        const std::shared_ptr<TypeNode>& elementTypeNode = generic->typeParameters[0];
        llvm::Type* elementType = context.getLLVMType(elementTypeNode, context.TheContext);

        // Пустой литерал это NoneNode, у него нет элементов
        static const std::vector<std::shared_ptr<ASTNode>> noElements;
        auto block = std::dynamic_pointer_cast<BlockNode>(literal);
        const auto& elements = block ? block->statements : noElements;

        llvm::Value* array = context.createArray(elementType, context.Builder.getInt32(elements.size()));
        llvm::Value* data = context.getArrayData(array);

        for (size_t i = 0; i < elements.size(); i++) {
            llvm::Value* value = emitValue(context, elements[i], elementTypeNode);
            context.Builder.CreateStore(value, context.Builder.CreateConstGEP1_64(elementType, data, i, "element_ptr"));
        }

        return array;
    }

    void emitCopyInto(CodeGenContext& context, CallNode& node)
    {
        auto& b = context.Builder;
        auto array = std::dynamic_pointer_cast<GenericTypeNode>(node.arguments[0]->inferredType);
        auto* element = context.getLLVMType(array->typeParameters[0], context.TheContext);
        auto i32 = std::make_shared<SimpleTypeNode>("i32");
        auto wide = [&](llvm::Value* value) { return b.CreateZExt(value, b.getInt64Ty()); };

        // Сначала все аргументы слева направо. Последний может изменить длину или переместить буфер.
        auto* dst = emitValue(context, node.arguments[0], array);
        auto* dstOffset = wide(emitValue(context, node.arguments[1], i32));
        // Источник массив или строка: строка это указатель сразу на байты, длина лежит перед ними
        const auto sourceType = node.arguments[2]->inferredType;
        const bool text = sourceType && sourceType->toString() == "string";
        auto* src = emitValue(context, node.arguments[2], text ? sourceType : array);
        auto srcLength = [&] { return wide(text ? context.getStringLength(src) : context.getArrayLength(src)); };
        const bool full = node.arguments.size() == 3;
        auto* srcOffset = full ? b.getInt64(0) : wide(emitValue(context, node.arguments[3], i32));
        auto* count = full ? srcLength() : wide(emitValue(context, node.arguments[4], i32));

        // Сумма двух расширенных u32 помещается в i64. Любой отрицательный i32 после
        // zext больше максимальной длины массива, даже при нулевом count.
        auto* valid = b.CreateICmpULE(b.CreateAdd(dstOffset, count), wide(context.getArrayLength(dst)));
        if (!full)
            valid = b.CreateAnd(valid, b.CreateICmpULE(b.CreateAdd(srcOffset, count), srcLength()));
        auto* fn = b.GetInsertBlock()->getParent();
        auto block = [&](const char* name) { return llvm::BasicBlock::Create(context.TheContext, name, fn); };
        auto* checked = block("copy.checked");
        auto* invalid = block("copy.invalid");
        auto* move = block("copy.move");
        auto* done = block("copy.done");
        b.CreateCondBr(valid, checked, invalid);
        b.SetInsertPoint(invalid);
        context.emitPanic("copyInto: range out of bounds", node.line);
        b.SetInsertPoint(checked);
        b.CreateCondBr(b.CreateICmpEQ(count, b.getInt64(0)), done, move);
        b.SetInsertPoint(move);
        auto* to = b.CreateGEP(element, context.getArrayData(dst), dstOffset);
        auto* from = b.CreateGEP(element, text ? src : context.getArrayData(src), srcOffset);
        const auto stride = context.TheModule->getDataLayout().getTypeAllocSize(element);
        b.CreateMemMove(to, llvm::MaybeAlign(), from, llvm::MaybeAlign(), b.CreateMul(count, b.getInt64(stride)));
        b.CreateBr(done);
        b.SetInsertPoint(done);
    }

    void ensureCapacity(CodeGenContext& context, llvm::Value* array, llvm::Type* element, llvm::Value* requested, int line)
    {
        auto& b = context.Builder;
        auto* ensure = context.getOrDeclareFunction("ms_array_ensure", llvm::FunctionType::get(b.getVoidTy(),
            {b.getPtrTy(), b.getInt64Ty(), b.getInt64Ty(), b.getInt32Ty(), b.getInt32Ty()}, false));
        const auto bytes = context.TheModule->getDataLayout().getTypeAllocSize(element);
        context.emitCall(ensure, {array, requested, b.getInt64(bytes), b.getInt32(element->isPointerTy()), b.getInt32(line)});
    }

    // Ссылки публикуем по одной: при панике в init все видимые элементы остаются валидными.
    static void initReferences(CodeGenContext& context, llvm::Value* array, llvm::Value* length,
                               const std::shared_ptr<TypeNode>& element, CallNode& node)
    {
        auto& b = context.Builder;
        auto* function = b.GetInsertBlock()->getParent();
        auto block = [&](const char* name) { return llvm::BasicBlock::Create(context.TheContext, name, function); };
        auto* test = block("array.init.test");
        auto* body = block("array.init.body");
        auto* done = block("array.init.done");
        b.CreateBr(test);
        b.SetInsertPoint(test);
        auto* index = context.getArrayLength(array);
        b.CreateCondBr(b.CreateICmpULT(index, length), body, done);
        b.SetInsertPoint(body);
        llvm::Value* value;
        const auto name = element->toString();
        if (name == "string") value = context.createString("");
        else if (name.starts_with("array<") || name.starts_with("map<"))
            value = emitLiteral(context, nullptr, element);
        else {
            value = Objects::emitNew(context, name, node.init);
            if (!node.init.empty()) {
                auto init = context.Structs.at(name).methods.at(node.init);
                context.emitCall(declareUserFunction(context, *init), {value});
            }
            // Пользовательский конструктор может обратиться к этому же массиву.
            auto* changed = block("array.init.changed");
            auto* store = block("array.init.store");
            b.CreateCondBr(b.CreateICmpNE(index, context.getArrayLength(array)), changed, store);
            b.SetInsertPoint(changed);
            context.emitPanic("array changed during initialization", node.line);
            b.SetInsertPoint(store);
        }
        b.CreateStore(value, b.CreateGEP(b.getPtrTy(), context.getArrayData(array), index));
        b.CreateStore(b.CreateAdd(index, b.getInt32(1)), b.CreateStructGEP(context.getArrayStruct(), array, 1));
        b.CreateBr(test);
        b.SetInsertPoint(done);
    }

    llvm::Value* emitSizing(CodeGenContext& context, CallNode& node)
    {
        auto& b = context.Builder;
        auto arrayType = std::dynamic_pointer_cast<GenericTypeNode>(
            node.makeElementType ? node.inferredType : node.arguments[0]->inferredType);
        const auto element = arrayType->typeParameters[0];
        auto* type = context.getLLVMType(element, context.TheContext);
        auto* bytes = b.getInt64(context.TheModule->getDataLayout().getTypeAllocSize(type));
        auto* refs = b.getInt32(type->isPointerTy());
        auto* line = b.getInt32(node.line);
        auto size = [&](size_t i) { return emitValue(context, node.arguments[i], std::make_shared<SimpleTypeNode>("i32")); };
        llvm::Value* array;
        llvm::Value* length;
        if (node.makeElementType) {
            length = size(0);
            auto* capacity = node.arguments.size() == 2 ? size(1) : length;
            auto* make = context.getOrDeclareFunction("ms_array_make", llvm::FunctionType::get(b.getPtrTy(),
                {b.getInt32Ty(), b.getInt32Ty(), b.getInt64Ty(), b.getInt32Ty(), b.getInt32Ty()}, false));
            array = context.emitCall(make, {length, capacity, bytes, refs, line}, "array");
        } else {
            array = emitValue(context, node.arguments[0], arrayType);
            if (node.callee == "capacity")
                return b.CreateLoad(b.getInt32Ty(), b.CreateStructGEP(context.getArrayStruct(), array, 2), "capacity");
            length = size(1);
            if (node.callee == "reserve") {
                ensureCapacity(context, array, type, b.CreateSExt(length, b.getInt64Ty()), node.line);
                return nullptr;
            }
        }
        auto* resize = context.getOrDeclareFunction("ms_array_resize", llvm::FunctionType::get(b.getVoidTy(),
            {b.getPtrTy(), b.getInt32Ty(), b.getInt64Ty(), b.getInt32Ty(), b.getInt32Ty()}, false));
        context.emitCall(resize, {array, length, bytes, refs, line});
        if (type->isPointerTy()) initReferences(context, array, length, element, node);
        return node.makeElementType ? array : nullptr;
    }

    llvm::Value* handleArrayInitialization(CodeGenContext& context, VariableAssignNode& node, llvm::Type* varType, const std::shared_ptr<TypeNode>& arrayType)
    {
        llvm::Value* array = emitLiteral(context, node.expression, arrayType);

        llvm::AllocaInst* variable = context.createEntryAlloca(varType, node.name);
        context.Builder.CreateStore(array, variable);
        context.NamedValues[node.name] = variable;
        return variable;
    }

    llvm::Value* emitElementPtr(CodeGenContext& context, AccessExpression& root, llvm::Type*& elementType, bool forWrite, llvm::Value** lateFlag)
    {
        ASTGen codeGen(context);
        root.expression->accept(codeGen);
        if (!codeGen.getResult())
            throw std::runtime_error("Codegen Error: access through [] and . is not implemented for: " + root.baseName);
        llvm::Value* base = TypeConversions::loadValueIfPointer(context, codeGen.getResult());

        // Каждое звено говорит своей нотацией, как получено следующее. Следующее звено хранит индекс или имя поля и тип результата
        AccessExpression* link = &root;
        std::shared_ptr<TypeNode> currentType = root.expression->inferredType;
        llvm::Value* elementPtr = nullptr;
        bool isVoidCall = false;
        unsigned fixedCount = 0;
        while (auto next = std::dynamic_pointer_cast<AccessExpression>(link->nextAccess)) {
            // Уже не последнее звено: то, что лежит по адресу, это следующий объект
            if (fixedCount) base = elementPtr;
            else if (elementPtr)
                base = context.Builder.CreateLoad(context.Builder.getPtrTy(), elementPtr, "nested_object");

            if (!next->inferredType)
                throw std::runtime_error("Codegen Error: unknown type in access chain: " + root.baseName);

            elementType = context.getLLVMType(next->inferredType, context.TheContext);

            auto resultType = std::dynamic_pointer_cast<GenericTypeNode>(currentType);
            if (link->notation == "." && resultType && resultType->baseName == "result") {
                llvm::StructType* layout = context.getResultStruct(currentType);
                const std::string member = next->baseName;
                if (member == "value") {
                    // Значения нет: останавливаемся с исходной причиной ошибки
                    llvm::Value* ok = context.Builder.CreateLoad(context.Builder.getInt8Ty(), context.Builder.CreateStructGEP(layout, base, 0), "ok");
                    llvm::Function* function = context.Builder.GetInsertBlock()->getParent();
                    llvm::BasicBlock* failBlock = llvm::BasicBlock::Create(context.TheContext, "result.fail", function);
                    llvm::BasicBlock* okBlock = llvm::BasicBlock::Create(context.TheContext, "result.ok", function);
                    context.Builder.CreateCondBr(context.Builder.CreateICmpNE(ok, context.Builder.getInt8(0)), okBlock, failBlock);

                    context.Builder.SetInsertPoint(failBlock);
                    llvm::Value* error = context.Builder.CreateLoad(context.Builder.getPtrTy(), context.Builder.CreateStructGEP(layout, base, 2), "error");
                    llvm::Function* panic = context.getOrDeclareFunction("ms_panic_result",
                        llvm::FunctionType::get(context.Builder.getVoidTy(), {context.Builder.getPtrTy(), context.Builder.getInt32Ty()}, false));
                    context.Builder.CreateCall(panic, {error, context.Builder.getInt32(context.sourceLine(next->line)), context.PanicContext});
                    context.propagatePanic();

                    context.Builder.SetInsertPoint(okBlock);
                    elementPtr = context.Builder.CreateStructGEP(layout, base, 3, "value");
                } else {
                    // ok хранится байтом: чтение i1 берёт из него 0 или 1
                    const unsigned index = member == "ok" ? 0 : member == "code" ? 1 : 2;
                    elementPtr = context.Builder.CreateStructGEP(layout, base, index, member);
                }
            } else if (link->notation == "." && currentType && currentType->toString() == "panic_info") {
                elementPtr = context.Builder.CreateStructGEP(context.getPanicStruct(), base, next->baseName == "line" ? 1 : 2);
            } else if (link->notation == "[]" && Maps::isMap(currentType)) {
                // Только последнее звено записи создаёт ключ: в m[k][0] = x ключ k должен уже быть
                const bool createKey = forWrite && !next->nextAccess;
                elementPtr = Maps::emitSlot(context, base, Maps::emitKey(context, next->expression, currentType), createKey, next->line);
            } else if (link->notation == "[]" && currentType && currentType->toString() == "string") {
                next->expression->accept(codeGen);
                llvm::Value* index = TypeConversions::loadValueIfPointer(context, codeGen.getResult());
                index = TypeConversions::applyImplicitCast(context, index, next->expression->implicitCastTo, "", TypeConversions::isUnsignedNode(next->expression));
                llvm::Value* wideIndex = index->getType()->isIntegerTy(1) || TypeConversions::isUnsignedNode(next->expression)
                    ? context.Builder.CreateZExt(index, context.Builder.getInt64Ty(), "index")
                    : context.Builder.CreateSExt(index, context.Builder.getInt64Ty(), "index");
                elementPtr = context.getStringElementPtr(base, wideIndex, next->line);
            } else if (link->notation == "[]") {
                next->expression->accept(codeGen);
                llvm::Value* index = TypeConversions::loadValueIfPointer(context, codeGen.getResult());
                index = TypeConversions::applyImplicitCast(context, index, next->expression->implicitCastTo, "", TypeConversions::isUnsignedNode(next->expression));
                // Индекс без знака расширяем нулями сами: getArrayElementPtr расширяет со знаком
                if (TypeConversions::isUnsignedNode(next->expression) && !next->expression->implicitCastTo && !index->getType()->isIntegerTy(64))
                    index = context.Builder.CreateZExt(index, context.Builder.getInt64Ty(), "uindex");
                if (fixedCount) {
                    auto& b = context.Builder;
                    auto wide = b.CreateIntCast(index, b.getInt64Ty(), !index->getType()->isIntegerTy(1) && !TypeConversions::isUnsignedNode(next->expression));
                    context.checkIndex(wide, b.getInt32(fixedCount), next->line);
                    elementPtr = b.CreateGEP(elementType, base, wide);
                    fixedCount = 0;
                } else elementPtr = context.getArrayElementPtr(base, elementType, index, next->line);
            } else {
                auto layout = currentType ? context.Structs.find(currentType->toString()) : context.Structs.end();
                if (layout == context.Structs.end())
                    throw std::runtime_error("Codegen Error: . used on something that is not a struct: " + root.baseName);

                // Вызов метода: результат кладём во временную ячейку, чтобы цепочка шла дальше как обычно
                // Пропускаем проверку только на последнем поле при записи, defined и unset.
                // Вызов func-поля всегда читает замыкание.
                if (auto it = layout->second.lateFlags.find(next->baseName); it != layout->second.lateFlags.end()) {
                    auto& b = context.Builder;
                    auto flag = b.CreateStructGEP(layout->second.type, base, it->second, "late.flag");
                    if (lateFlag && !next->nextAccess && !std::dynamic_pointer_cast<CallNode>(next->expression)) {
                        *lateFlag = flag;
                    } else {
                        auto function = b.GetInsertBlock()->getParent();
                        auto ready = llvm::BasicBlock::Create(context.TheContext, "late.ready", function);
                        auto empty = llvm::BasicBlock::Create(context.TheContext, "late.empty", function);
                        b.CreateCondBr(b.CreateLoad(b.getInt1Ty(), flag), ready, empty);
                        b.SetInsertPoint(empty);
                        context.emitPanic("Uninitialized late field: " + next->baseName, next->line);
                        b.SetInsertPoint(ready);
                    }
                }
                if (auto call = std::dynamic_pointer_cast<CallNode>(next->expression)) {
                    // h.run(4): run это поле типа func, зовём лежащее в нём замыкание
                    if (call->functionValueType) {
                        llvm::Value* field = context.Builder.CreateStructGEP(layout->second.type, base, layout->second.fieldIndex.at(call->callee), call->callee);
                        llvm::Value* closure = context.Builder.CreateLoad(context.Builder.getPtrTy(), field, "closure");
                        llvm::Value* returned = emitClosureCall(context, closure, call->functionValueType, call->arguments);
                        if (!returned) {
                            elementPtr = nullptr;
                            isVoidCall = true;
                        } else {
                            elementPtr = context.createEntryAlloca(elementType, "field_call_result");
                            context.Builder.CreateStore(returned, elementPtr);
                        }
                        currentType = next->inferredType;
                        link = next.get();
                        continue;
                    }
                    auto method = layout->second.methods.at(call->callee);
                    llvm::Function* function = declareUserFunction(context, *method);

                    std::vector<llvm::Value*> arguments{base};
                    for (size_t i = 0; i < call->arguments.size(); i++) {
                        arguments.push_back(emitValue(context, call->arguments[i], method->parameters[i + 1].first));
                    }

                    llvm::Value* returned = context.emitCall(function, arguments);
                    if (elementType->isVoidTy()) {
                        elementPtr = nullptr;
                        isVoidCall = true;
                    } else {
                        elementPtr = context.createEntryAlloca(elementType, "method_result");
                        context.Builder.CreateStore(returned, elementPtr);
                    }

                    currentType = next->inferredType;
                    link = next.get();
                    continue;
                }

                const auto fieldIndex = layout->second.fieldIndex.at(next->baseName);
                fixedCount = layout->second.fields.at(fieldIndex)->fixedCount;
                elementPtr = context.Builder.CreateStructGEP(layout->second.type, base, fieldIndex, next->baseName);
            }

            currentType = next->inferredType;
            link = next.get();
        }

        if (!elementPtr && !isVoidCall)
            throw std::runtime_error("Codegen Error: access through . is not implemented for: " + root.baseName);
        return elementPtr;
    }
}
