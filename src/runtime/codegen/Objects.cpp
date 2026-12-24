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

    // В другой поток массив, map, структура и func с захваченным уходят копией. result не меняется, поэтому копия нужна,
    // только если внутри него объект. Строки неизменяемые, chan и task затем и нужны, чтобы их делили
    bool needsDeepCopy(CodeGenContext& context, const std::shared_ptr<TypeNode>& type)
    {
        if (auto generic = std::dynamic_pointer_cast<GenericTypeNode>(type)) {
            if (generic->baseName == "result") return needsDeepCopy(context, generic->typeParameters[0]);
            return generic->baseName == "array" || generic->baseName == "map" || generic->baseName == "func";
        }
        return type && context.Structs.count(type->toString());
    }

    // Лежит ли внутри значение func: что оно захватило, по типу не видно
    bool holdsFunction(CodeGenContext& context, const std::shared_ptr<TypeNode>& type)
    {
        std::set<std::string> seen;
        std::function<bool(const std::shared_ptr<TypeNode>&)> holds = [&](const std::shared_ptr<TypeNode>& inner) {
            if (!inner || !seen.insert(inner->toString()).second) return false;
            if (auto generic = std::dynamic_pointer_cast<GenericTypeNode>(inner))
                return generic->baseName == "func" || std::any_of(generic->typeParameters.begin(), generic->typeParameters.end(), holds);
            auto layout = context.Structs.find(inner->toString());
            return layout != context.Structs.end() && std::any_of(layout->second.fields.begin(), layout->second.fields.end(),
                [&](const auto& field) { return holds(fieldType(*field)); });
        };
        return holds(type);
    }

    // Есть ли внутри объекта ссылки, которые тоже надо скопировать. У array<i32> нет
    static bool hasDeepParts(CodeGenContext& context, const std::shared_ptr<TypeNode>& type)
    {
        if (auto generic = std::dynamic_pointer_cast<GenericTypeNode>(type))
            return needsDeepCopy(context, generic->typeParameters.back());
        const auto& fields = context.Structs.at(type->toString()).fields;
        return std::any_of(fields.begin(), fields.end(), [&](const auto& field) { return needsDeepCopy(context, fieldType(*field)); });
    }

    static llvm::Function* deepFixFunction(CodeGenContext& context, const std::shared_ptr<TypeNode>& type);

    static llvm::Value* copyBytes(CodeGenContext& context, llvm::Value* source, llvm::StructType* layout)
    {
        llvm::Value* size = llvm::ConstantExpr::getSizeOf(layout);
        llvm::Value* copy = context.allocateObject(size, true, "copy");
        context.Builder.CreateMemCpy(copy, llvm::Align(8), source, llvm::Align(8), size);
        return copy;
    }

    // Тело копировщика (source, state): вернуть уже готовую копию или сделать новую и записать её в state
    static void emitCopyOnce(CodeGenContext& context, llvm::Function* function, const std::function<llvm::Value*()>& makeCopy,
                             const std::function<llvm::Function*()>& makeFix)
    {
        auto& b = context.Builder;
        llvm::Type* ptr = b.getPtrTy();
        llvm::Value* source = function->getArg(0);
        llvm::Value* state = function->getArg(1);
        llvm::Value* found = b.CreateCall(context.getOrDeclareFunction("ms_copy_find",
            llvm::FunctionType::get(ptr, {ptr, ptr}, false)), {state, source}, "found");
        auto* ready = llvm::BasicBlock::Create(context.TheContext, "copy.ready", function);
        auto* fresh = llvm::BasicBlock::Create(context.TheContext, "copy.new", function);
        b.CreateCondBr(b.CreateIsNotNull(found), ready, fresh);
        b.SetInsertPoint(ready);
        b.CreateRet(found);

        b.SetInsertPoint(fresh);
        llvm::Value* copy = makeCopy();
        llvm::Value* fix = makeFix();
        if (!fix) fix = llvm::ConstantPointerNull::get(b.getPtrTy());
        b.CreateCall(context.getOrDeclareFunction("ms_copy_add",
            llvm::FunctionType::get(b.getVoidTy(), {ptr, ptr, ptr, ptr}, false)), {state, source, copy, fix});
        b.CreateRet(copy);
    }

    // ptr __ms_deep_copy.<тип>(ptr source, ptr state): готовая копия из state или новая поверхностная.
    // Ссылки внутри неё поправит __ms_deep_fix, его по очереди зовёт ms_copy_finish (rt.d)
    static llvm::Function* deepCopyFunction(CodeGenContext& context, const std::shared_ptr<TypeNode>& type)
    {
        const std::string name = "__ms_deep_copy." + type->toString();
        if (llvm::Function* existing = context.TheModule->getFunction(name)) return existing; // и рекурсивный тип зовёт сам себя

        auto& b = context.Builder;
        llvm::Type* ptr = b.getPtrTy();
        llvm::Function* function = llvm::Function::Create(llvm::FunctionType::get(ptr, {ptr, ptr}, false),
            llvm::Function::InternalLinkage, name, context.TheModule.get());
        llvm::IRBuilderBase::InsertPointGuard guard(b);
        llvm::Value* source = function->getArg(0);
        b.SetInsertPoint(llvm::BasicBlock::Create(context.TheContext, "entry", function));
        // Пустая ссылка бывает у значения внутри result с ошибкой
        auto* present = llvm::BasicBlock::Create(context.TheContext, "copy.present", function);
        auto* absent = llvm::BasicBlock::Create(context.TheContext, "copy.absent", function);
        b.CreateCondBr(b.CreateIsNotNull(source), present, absent);
        b.SetInsertPoint(absent);
        b.CreateRet(source);
        b.SetInsertPoint(present);

        auto generic = std::dynamic_pointer_cast<GenericTypeNode>(type);
        if (generic && generic->baseName == "func") {
            // Что захвачено, знает только место, где замыкание создали: его копировщик лежит в самом замыкании
            llvm::Value* copier = b.CreateLoad(ptr, b.CreateStructGEP(context.getClosureStruct({}), source, 1), "copier");
            b.CreateRet(b.CreateCall(function->getFunctionType(), copier, {source, function->getArg(1)}));
            return function;
        }
        emitCopyOnce(context, function, [&] {
            if (generic && generic->baseName == "result") return copyBytes(context, source, context.getResultStruct(type));
            return emitCopy(context, source, type);
        }, [&] { return hasDeepParts(context, type) ? deepFixFunction(context, type) : nullptr; });
        return function;
    }

    // void __ms_deep_fix.<тип>(ptr copy, ptr state): вложенные массивы, map и структуры в копии заменяет их копиями
    static llvm::Function* deepFixFunction(CodeGenContext& context, const std::shared_ptr<TypeNode>& type)
    {
        const std::string name = "__ms_deep_fix." + type->toString();
        if (llvm::Function* existing = context.TheModule->getFunction(name)) return existing;

        auto& b = context.Builder;
        llvm::Type* ptr = b.getPtrTy();
        llvm::Function* function = llvm::Function::Create(llvm::FunctionType::get(b.getVoidTy(), {ptr, ptr}, false),
            llvm::Function::InternalLinkage, name, context.TheModule.get());
        llvm::IRBuilderBase::InsertPointGuard guard(b);
        llvm::Value* copy = function->getArg(0);
        llvm::Value* state = function->getArg(1);
        b.SetInsertPoint(llvm::BasicBlock::Create(context.TheContext, "entry", function));
        const auto replace = [&](llvm::Function* inner, llvm::Value* slot) {
            b.CreateStore(b.CreateCall(inner, {b.CreateLoad(ptr, slot), state}), slot);
        };

        auto generic = std::dynamic_pointer_cast<GenericTypeNode>(type);
        if (generic && generic->baseName == "result") {
            replace(deepCopyFunction(context, generic->typeParameters[0]), b.CreateStructGEP(context.getResultStruct(type), copy, 3));
        } else if (generic && generic->baseName == "map") {
            b.CreateCall(context.getOrDeclareFunction("ms_map_copy_values",
                llvm::FunctionType::get(b.getVoidTy(), {ptr, ptr, ptr}, false)),
                {copy, deepCopyFunction(context, generic->typeParameters[1]), state});
        } else if (generic) {
            llvm::Function* inner = deepCopyFunction(context, generic->typeParameters[0]);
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
            replace(inner, b.CreateGEP(ptr, data, index));
            index->addIncoming(b.CreateAdd(index, b.getInt32(1)), body);
            b.CreateBr(loop);
            b.SetInsertPoint(done);
        } else {
            const StructLayout& layout = context.Structs.at(type->toString());
            for (const auto& field : layout.fields) {
                if (!needsDeepCopy(context, fieldType(*field))) continue;
                llvm::Function* inner = deepCopyFunction(context, fieldType(*field));
                llvm::Value* slot = b.CreateStructGEP(layout.type, copy, layout.fieldIndex.at(field->name));
                llvm::BasicBlock* done = nullptr;
                if (field->isLate) {
                    auto flag = b.CreateStructGEP(layout.type, copy, layout.lateFlags.at(field->name));
                    auto present = llvm::BasicBlock::Create(context.TheContext, "copy.present", function);
                    done = llvm::BasicBlock::Create(context.TheContext, "copy.next", function);
                    b.CreateCondBr(b.CreateLoad(b.getInt1Ty(), flag), present, done);
                    b.SetInsertPoint(present);
                }
                replace(inner, slot);
                if (done) {
                    b.CreateBr(done);
                    b.SetInsertPoint(done);
                }
            }
        }
        b.CreateRetVoid();
        return function;
    }

    // Копировщик замыкания: своя копия захваченных объектов для другого потока. Если функция target трогает изменяемую
    // глобальную, checkSpawnGlobals в конце сборки заменит тело отказом
    llvm::Function* closureCopier(CodeGenContext& context, llvm::Function* target, const std::string& name, const Captures& captures)
    {
        const std::string copierName = "__ms_closure_copy." + target->getName().str();
        if (llvm::Function* existing = context.TheModule->getFunction(copierName)) return existing;
        auto& b = context.Builder;
        llvm::Type* ptr = b.getPtrTy();
        llvm::Function* function = llvm::Function::Create(llvm::FunctionType::get(ptr, {ptr, ptr}, false),
            llvm::Function::InternalLinkage, copierName, context.TheModule.get());
        context.ClosureCopiers.push_back({function, target, name});
        llvm::IRBuilderBase::InsertPointGuard guard(b);
        b.SetInsertPoint(llvm::BasicBlock::Create(context.TheContext, "entry", function));
        // Захваченное числом или строкой не меняется, такое замыкание можно делить
        if (std::none_of(captures.begin(), captures.end(), [&](const auto& capture) { return needsDeepCopy(context, capture.first); })) {
            b.CreateRet(function->getArg(0));
            return function;
        }
        auto layout = context.getClosureStruct(captures);
        emitCopyOnce(context, function, [&] { return copyBytes(context, function->getArg(0), layout); }, [&] {
            llvm::Function* fix = llvm::Function::Create(llvm::FunctionType::get(b.getVoidTy(), {ptr, ptr}, false),
                llvm::Function::InternalLinkage, "__ms_closure_fix." + target->getName().str(), context.TheModule.get());
            llvm::IRBuilderBase::InsertPointGuard inner(b);
            b.SetInsertPoint(llvm::BasicBlock::Create(context.TheContext, "entry", fix));
            for (size_t i = 0; i < captures.size(); i++) {
                if (!needsDeepCopy(context, captures[i].first)) continue;
                llvm::Value* slot = b.CreateStructGEP(layout, fix->getArg(0), i + 2);
                b.CreateStore(b.CreateCall(deepCopyFunction(context, captures[i].first), {b.CreateLoad(ptr, slot), fix->getArg(1)}), slot);
            }
            b.CreateRetVoid();
            return fix;
        });
        return function;
    }

    // Заменяет объекты в ячейках глубокими копиями. Все ячейки копируются вместе: если две переменные
    // указывали на один объект, в другом потоке они тоже укажут на одну копию
    void deepCopySlots(CodeGenContext& context, const std::vector<std::pair<std::shared_ptr<TypeNode>, llvm::Value*>>& slots, int line)
    {
        auto& b = context.Builder;
        llvm::Type* ptr = b.getPtrTy();
        llvm::Value* state = nullptr;
        for (const auto& [type, slot] : slots) {
            if (!needsDeepCopy(context, type)) continue;
            if (!state) {
                state = context.createEntryAlloca(llvm::ArrayType::get(b.getInt64Ty(), 28), "copy.state"); // CopyState в rt.d
                b.CreateCall(context.getOrDeclareFunction("ms_copy_begin", llvm::FunctionType::get(b.getVoidTy(), {ptr}, false)), {state});
            }
            b.CreateStore(b.CreateCall(deepCopyFunction(context, type), {b.CreateLoad(ptr, slot), state}), slot);
        }
        if (state)
            context.emitCall(context.getOrDeclareFunction("ms_copy_finish",
                llvm::FunctionType::get(b.getVoidTy(), {ptr, b.getInt32Ty()}, false)), {state, b.getInt32(context.sourceLine(line))});
    }

    llvm::Value* deepCopy(CodeGenContext& context, llvm::Value* value, const std::shared_ptr<TypeNode>& type, int line)
    {
        if (!needsDeepCopy(context, type)) return value;
        llvm::Value* slot = context.createEntryAlloca(value->getType(), "copy.slot");
        context.Builder.CreateStore(value, slot);
        deepCopySlots(context, {{type, slot}}, line);
        return context.Builder.CreateLoad(value->getType(), slot, "copied");
    }
}
