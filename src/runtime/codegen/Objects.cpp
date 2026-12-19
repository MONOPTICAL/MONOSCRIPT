#include "../headers/CodeGenHandlers.h"
#include "../headers/ASTVisitors.h"

namespace Objects
{
    static std::shared_ptr<TypeNode> fieldType(const VariableAssignNode& field)
    {
        return field.inferredType ? field.inferredType : field.type;
    }

    // Значение по умолчанию без побочных эффектов: его можно не вычислять, если init всё равно перезапишет поле
    static bool isPlainLiteral(const std::shared_ptr<ASTNode>& node)
    {
        if (!node || std::dynamic_pointer_cast<NumberNode>(node) || std::dynamic_pointer_cast<FloatNumberNode>(node)
            || std::dynamic_pointer_cast<StringNode>(node) || std::dynamic_pointer_cast<NoneNode>(node))
            return true;
        if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node))
            return unary->op == "neg" && isPlainLiteral(unary->operand);
        if (auto block = std::dynamic_pointer_cast<BlockNode>(node)) { // литерал [1, 2, "x"]
            for (const auto& element : block->statements)
                if (!element || !isPlainLiteral(element)) return false;
            return true;
        }
        return false;
    }

    // Выражение точно не видит self: тогда объект до него не дотянется, пока init его заполняет.
    // Неизвестный вид узла считаем опасным
    static bool avoidsSelf(const std::shared_ptr<ASTNode>& node, const StructLayout& layout)
    {
        if (!node || isPlainLiteral(node)) return true;
        if (auto identifier = std::dynamic_pointer_cast<IdentifierNode>(node)) return identifier->name != "self";
        if (auto binary = std::dynamic_pointer_cast<BinaryOpNode>(node)) {
            if (binary->op == "|>") return (binary->pipeBinding.empty() || avoidsSelf(binary->left, layout)) && avoidsSelf(binary->pipe, layout);
            return avoidsSelf(binary->left, layout) && avoidsSelf(binary->right, layout);
        }
        if (auto unary = std::dynamic_pointer_cast<UnaryOpNode>(node)) return avoidsSelf(unary->operand, layout);
        if (auto block = std::dynamic_pointer_cast<BlockNode>(node)) {
            for (const auto& element : block->statements) if (!avoidsSelf(element, layout)) return false;
            return true;
        }
        if (auto call = std::dynamic_pointer_cast<CallNode>(node)) {
            if (layout.methods.count(call->callee) || call->callee.starts_with("init")) return false; // метод видит self
            for (const auto& argument : call->arguments) if (!avoidsSelf(argument, layout)) return false;
            return true;
        }
        if (auto access = std::dynamic_pointer_cast<AccessExpression>(node)) {
            for (auto link = access; link; link = std::dynamic_pointer_cast<AccessExpression>(link->nextAccess)) {
                if (link->baseName == "self" || !avoidsSelf(link->expression, layout)) return false;
                if (link->nextAccess && !std::dynamic_pointer_cast<AccessExpression>(link->nextAccess)) return false;
            }
            return true;
        }
        return false;
    }

    // Поля, которые init присваивает первыми инструкциями, ещё до любого обращения к self.
    // Смотрим только начало тела: первая же другая инструкция останавливает разбор
    static std::set<std::string> fieldsAssignedFirst(const FunctionNode& init, const StructLayout& layout)
    {
        std::set<std::string> fields;
        auto body = std::dynamic_pointer_cast<BlockNode>(init.body);
        if (!body) return fields;
        for (const auto& statement : body->statements) {
            auto assign = std::dynamic_pointer_cast<ReassignMemberNode>(statement);
            auto target = assign ? std::dynamic_pointer_cast<AccessExpression>(assign->accessExpression) : nullptr;
            auto member = target ? std::dynamic_pointer_cast<AccessExpression>(target->nextAccess) : nullptr;
            // Ровно self.поле = выражение: без индекса и без продолжения цепочки
            if (!target || target->baseName != "self" || target->notation != "." || target->expression && !std::dynamic_pointer_cast<IdentifierNode>(target->expression)
                || !member || member->nextAccess || !member->notation.empty() || !avoidsSelf(assign->expression, layout))
                break;
            fields.insert(target->memberName);
        }
        return fields;
    }

    // Раскладка нужна до генерации функций: P() можно вызвать раньше объявления структуры
    void registerStruct(CodeGenContext& context, StructNode& node)
    {
        StructLayout layout;
        layout.node = &node;

        std::vector<llvm::Type*> fieldTypes;
        if (auto body = std::dynamic_pointer_cast<BlockNode>(node.body)) {
            for (const auto& statement : body->statements) {
                if (auto method = std::dynamic_pointer_cast<FunctionNode>(statement))
                    layout.methods[method->name] = method;

                auto field = std::dynamic_pointer_cast<VariableAssignNode>(statement);
                if (!field) continue;

                llvm::Type* type = context.getLLVMType(fieldType(*field), context.TheContext);
                if (field->fixedCount) type = llvm::ArrayType::get(type, field->fixedCount);
                layout.fieldIndex[field->name] = fieldTypes.size();
                layout.fields.push_back(field);
                layout.hasReferences = layout.hasReferences || type->isPointerTy();
                fieldTypes.push_back(type);
            }
        }
        // Флаги после данных сохраняют обычные индексы пользовательских полей.
        for (const auto& field : layout.fields) {
            if (!field->isLate) continue;
            layout.lateFlags[field->name] = fieldTypes.size();
            fieldTypes.push_back(context.Builder.getInt1Ty());
        }
        layout.type = llvm::StructType::create(context.TheContext, fieldTypes, "ms_struct_" + node.name);

        layout.constructor = llvm::Function::Create(
            llvm::FunctionType::get(llvm::PointerType::get(context.TheContext, 0), {context.Builder.getPtrTy()}, false),
            llvm::Function::PrivateLinkage, "__ms_new_" + node.name, context.TheModule.get()
        );

        layout.constructor->addFnAttr("ms.panic_context");

        for (const auto& [name, method] : layout.methods) {
            if (name != "init" && !name.starts_with("init(")) continue;
            std::set<std::string> skipped;
            for (const auto& field : fieldsAssignedFirst(*method, layout)) {
                auto index = layout.fieldIndex.find(field);
                if (index != layout.fieldIndex.end() && isPlainLiteral(layout.fields[index->second]->expression))
                    skipped.insert(field);
            }
            if (skipped.empty()) continue;
            auto* constructor = llvm::Function::Create(layout.constructor->getFunctionType(), llvm::Function::PrivateLinkage,
                "__ms_new_" + node.name + "_for_" + name, context.TheModule.get());
            constructor->addFnAttr("ms.panic_context");
            layout.initConstructors[name] = constructor;
            layout.initSkippedFields[name] = std::move(skipped);
        }
        context.Structs[node.name] = layout;
    }

    llvm::Value* allocate(CodeGenContext& context, const StructLayout& layout)
    {
        const uint64_t size = context.TheModule->getDataLayout().getTypeAllocSize(layout.type);
        return context.allocateObject(context.Builder.getInt64(size), layout.hasReferences, "object");
    }

    // Значения по умолчанию вычисляются при каждом P(), поэтому конструктор это функция.
    // skipped: поля, которые init перезапишет сразу; в них ноль, значение по умолчанию не вычисляется
    static void emitConstructorBody(CodeGenContext& context, const StructLayout& layout, llvm::Function* constructor,
                                    const std::set<std::string>& skipped)
    {
        auto outerPanicContext = context.PanicContext;
        context.PanicContext = constructor->getArg(0);
        auto outerNamedValues = context.NamedValues;
        // Значение поля может читать глобальную переменную (Color.Blue), alloca чужой функции здесь не видна
        std::erase_if(context.NamedValues, [](const auto& entry) { return !llvm::isa_and_nonnull<llvm::GlobalValue>(entry.second); });

        context.Builder.SetInsertPoint(llvm::BasicBlock::Create(context.TheContext, "entry", constructor));
        llvm::Value* object = allocate(context, layout);

        for (size_t i = 0; i < layout.fields.size(); i++) {
            context.CurrentLine = layout.fields[i]->line;
            llvm::Value* field = context.Builder.CreateStructGEP(layout.type, object, i);
            if (layout.fields[i]->isLate) {
                auto flag = context.Builder.CreateStructGEP(layout.type, object, layout.lateFlags.at(layout.fields[i]->name));
                context.Builder.CreateStore(context.Builder.getFalse(), flag);
            }
            if (layout.node->reprC || layout.fields[i]->isLate || skipped.count(layout.fields[i]->name)) { // atomic-память не обнулена: ноль пишем сами
                context.Builder.CreateStore(llvm::Constant::getNullValue(layout.type->getElementType(i)), field);
                continue;
            }
            llvm::Value* value = Arrays::emitValue(context, layout.fields[i]->expression, fieldType(*layout.fields[i]));
            context.Builder.CreateStore(value, field);
        }
        context.Builder.CreateRet(object);

        context.Builder.ClearInsertionPoint();
        context.NamedValues = outerNamedValues;
        context.PanicContext = outerPanicContext;
    }

    void emitConstructor(CodeGenContext& context, StructNode& node)
    {
        const StructLayout& layout = context.Structs.at(node.name);
        emitConstructorBody(context, layout, layout.constructor, {});
        for (const auto& [name, constructor] : layout.initConstructors)
            emitConstructorBody(context, layout, constructor, layout.initSkippedFields.at(name));
    }

    llvm::Value* emitNew(CodeGenContext& context, const std::string& name, const std::string& init)
    {
        const StructLayout& layout = context.Structs.at(name);
        auto special = layout.initConstructors.find(init);
        return context.emitCall(special != layout.initConstructors.end() ? special->second : layout.constructor, {}, "object");
    }

    // Поверхностная копия: вложенные объекты остаются общими
    llvm::Value* emitCopy(CodeGenContext& context, llvm::Value* source, const std::shared_ptr<TypeNode>& type)
    {
        const llvm::Align align(8);

        if (Maps::isMap(type))
            return Maps::emitCopy(context, source);

        if (auto generic = std::dynamic_pointer_cast<GenericTypeNode>(type)) {
            llvm::Type* elementType = context.getLLVMType(generic->typeParameters[0], context.TheContext);
            llvm::Value* length = context.getArrayLength(source);
            llvm::Value* result = context.createArray(elementType, length);
            llvm::Value* bytes = context.Builder.CreateMul(
                context.Builder.CreateZExt(length, context.Builder.getInt64Ty()),
                context.Builder.getInt64(context.TheModule->getDataLayout().getTypeAllocSize(elementType))
            );
            context.Builder.CreateMemCpy(context.getArrayData(result), align, context.getArrayData(source), align, bytes);
            return result;
        }

        const StructLayout& layout = context.Structs.at(type->toString());
        llvm::Value* result = allocate(context, layout);
        context.Builder.CreateMemCpy(result, align, source, align, context.TheModule->getDataLayout().getTypeAllocSize(layout.type));
        return result;
    }

    // В другой поток массив, map и структура уходят копией. Строки неизменяемые, chan и task затем и нужны,
    // чтобы их делили. shortcut: func и result уходят как есть, объекты в их захвате или значении остаются общими
    static bool needsDeepCopy(CodeGenContext& context, const std::shared_ptr<TypeNode>& type)
    {
        if (auto generic = std::dynamic_pointer_cast<GenericTypeNode>(type))
            return generic->baseName == "array" || generic->baseName == "map";
        return type && context.Structs.count(type->toString());
    }

    // ptr __ms_deep_copy.<тип>(ptr): копия со всеми вложенными массивами, map и структурами.
    // shortcut: объекты с циклом ссылок (a.next = a) копируются бесконечно, нужен словарь уже скопированных, если такие появятся
    llvm::Function* deepCopyFunction(CodeGenContext& context, const std::shared_ptr<TypeNode>& type)
    {
        if (!needsDeepCopy(context, type)) return nullptr;
        const std::string name = "__ms_deep_copy." + type->toString();
        if (llvm::Function* existing = context.TheModule->getFunction(name)) return existing; // и рекурсивный тип зовёт сам себя

        auto& b = context.Builder;
        llvm::Type* ptr = b.getPtrTy();
        llvm::Function* function = llvm::Function::Create(llvm::FunctionType::get(ptr, {ptr}, false),
            llvm::Function::InternalLinkage, name, context.TheModule.get());
        auto savedBlock = b.GetInsertBlock();
        auto savedPoint = b.GetInsertPoint();
        b.SetInsertPoint(llvm::BasicBlock::Create(context.TheContext, "entry", function));

        llvm::Value* copy = emitCopy(context, function->getArg(0), type); // сначала поверхностная копия
        auto generic = std::dynamic_pointer_cast<GenericTypeNode>(type);
        if (generic && generic->baseName == "map") {
            if (llvm::Function* inner = deepCopyFunction(context, generic->typeParameters[1]))
                b.CreateCall(context.getOrDeclareFunction("ms_map_copy_values",
                    llvm::FunctionType::get(b.getVoidTy(), {ptr, ptr}, false)), {copy, inner});
        } else if (generic) {
            if (llvm::Function* inner = deepCopyFunction(context, generic->typeParameters[0])) {
                llvm::Value* length = context.getArrayLength(copy);
                llvm::Value* data = context.getArrayData(copy);
                llvm::BasicBlock* before = b.GetInsertBlock();
                llvm::BasicBlock* loop = llvm::BasicBlock::Create(context.TheContext, "copy.loop", function);
                llvm::BasicBlock* body = llvm::BasicBlock::Create(context.TheContext, "copy.body", function);
                llvm::BasicBlock* done = llvm::BasicBlock::Create(context.TheContext, "copy.done", function);
                b.CreateBr(loop);
                b.SetInsertPoint(loop);
                llvm::PHINode* index = b.CreatePHI(b.getInt32Ty(), 2, "copy.index");
                index->addIncoming(b.getInt32(0), before);
                b.CreateCondBr(b.CreateICmpSLT(index, length), body, done);
                b.SetInsertPoint(body);
                llvm::Value* slot = b.CreateGEP(ptr, data, index);
                b.CreateStore(b.CreateCall(inner, {b.CreateLoad(ptr, slot)}), slot);
                index->addIncoming(b.CreateAdd(index, b.getInt32(1)), body);
                b.CreateBr(loop);
                b.SetInsertPoint(done);
            }
        } else {
            const StructLayout& layout = context.Structs.at(type->toString());
            for (const auto& field : layout.fields)
                if (llvm::Function* inner = deepCopyFunction(context, fieldType(*field))) {
                    llvm::Value* slot = b.CreateStructGEP(layout.type, copy, layout.fieldIndex.at(field->name));
                    llvm::BasicBlock* done = nullptr;
                    if (field->isLate) {
                        auto flag = b.CreateStructGEP(layout.type, copy, layout.lateFlags.at(field->name));
                        auto present = llvm::BasicBlock::Create(context.TheContext, "copy.present", function);
                        done = llvm::BasicBlock::Create(context.TheContext, "copy.next", function);
                        b.CreateCondBr(b.CreateLoad(b.getInt1Ty(), flag), present, done);
                        b.SetInsertPoint(present);
                    }
                    b.CreateStore(b.CreateCall(inner, {b.CreateLoad(ptr, slot)}), slot);
                    if (done) {
                        b.CreateBr(done);
                        b.SetInsertPoint(done);
                    }
                }
        }
        b.CreateRet(copy);
        if (savedBlock) b.SetInsertPoint(savedBlock, savedPoint);
        else b.ClearInsertionPoint();
        return function;
    }
}
