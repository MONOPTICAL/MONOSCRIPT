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

    llvm::Value* handleArrayInitialization(CodeGenContext& context, VariableAssignNode& node, llvm::Type* varType, const std::shared_ptr<TypeNode>& arrayType)
    {
        llvm::Value* array = emitLiteral(context, node.expression, arrayType);

        llvm::AllocaInst* variable = context.createEntryAlloca(varType, node.name);
        context.Builder.CreateStore(array, variable);
        context.NamedValues[node.name] = variable;
        return variable;
    }

    llvm::Value* emitElementPtr(CodeGenContext& context, AccessExpression& root, llvm::Type*& elementType, bool forWrite)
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
        while (auto next = std::dynamic_pointer_cast<AccessExpression>(link->nextAccess)) {
            // Уже не последнее звено: то, что лежит по адресу, это следующий объект
            if (elementPtr)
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
                elementPtr = context.emitCall(context.getOrDeclareFunction("ms_str_at",
                    llvm::FunctionType::get(context.Builder.getPtrTy(), {context.Builder.getPtrTy(), context.Builder.getInt64Ty(), context.Builder.getInt32Ty()}, false)),
                    {base, wideIndex, context.Builder.getInt32(context.sourceLine(next->line))}, "char_ptr");
            } else if (link->notation == "[]") {
                next->expression->accept(codeGen);
                llvm::Value* index = TypeConversions::loadValueIfPointer(context, codeGen.getResult());
                index = TypeConversions::applyImplicitCast(context, index, next->expression->implicitCastTo, "", TypeConversions::isUnsignedNode(next->expression));
                // Индекс без знака расширяем нулями сами: getArrayElementPtr расширяет со знаком
                if (TypeConversions::isUnsignedNode(next->expression) && !next->expression->implicitCastTo && !index->getType()->isIntegerTy(64))
                    index = context.Builder.CreateZExt(index, context.Builder.getInt64Ty(), "uindex");
                elementPtr = context.getArrayElementPtr(base, elementType, index, next->line);
            } else {
                auto layout = currentType ? context.Structs.find(currentType->toString()) : context.Structs.end();
                if (layout == context.Structs.end())
                    throw std::runtime_error("Codegen Error: . used on something that is not a struct: " + root.baseName);

                // Вызов метода: результат кладём во временную ячейку, чтобы цепочка шла дальше как обычно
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

                elementPtr = context.Builder.CreateStructGEP(layout->second.type, base, layout->second.fieldIndex.at(next->baseName), next->baseName);
            }

            currentType = next->inferredType;
            link = next.get();
        }

        if (!elementPtr && !isVoidCall)
            throw std::runtime_error("Codegen Error: access through . is not implemented for: " + root.baseName);
        return elementPtr;
    }
}
