#include "../headers/ASTVisitors.h"
#include "../headers/CodeGenHandlers.h"

llvm::Function* declareUserFunction(CodeGenContext&, FunctionNode&);

// A C caller cannot provide the hidden panic context or unwind a MONOSCRIPT panic.
static llvm::Function* callbackThunk(CodeGenContext& ctx, FunctionNode& fn) {
    auto target = declareUserFunction(ctx, fn);
    const auto name = "__ms_callback." + fn.name;
    if (auto existing = ctx.TheModule->getFunction(name)) return existing;
    auto args = target->getFunctionType()->params().drop_back();
    auto signature = llvm::FunctionType::get(target->getReturnType(), args, false);
    auto thunk = llvm::Function::Create(signature, llvm::Function::InternalLinkage, name, ctx.TheModule.get());
    llvm::IRBuilder<> b(llvm::BasicBlock::Create(ctx.TheContext, "entry", thunk));
    auto layout = ctx.getPanicStruct();
    auto panic = b.CreateAlloca(layout);
    b.CreateStore(llvm::Constant::getNullValue(layout), panic);
    b.CreateCall(ctx.getOrDeclareFunction("ms_stack_init",
        llvm::FunctionType::get(b.getVoidTy(), {b.getPtrTy()}, false)), {panic});
    std::vector<llvm::Value*> actual;
    for (auto& arg : thunk->args()) actual.push_back(&arg);
    actual.push_back(panic);
    auto value = b.CreateCall(target, actual);
    auto failed = llvm::BasicBlock::Create(ctx.TheContext, "panic", thunk);
    auto done = llvm::BasicBlock::Create(ctx.TheContext, "return", thunk);
    b.CreateCondBr(b.CreateIsNotNull(b.CreateLoad(b.getInt8Ty(), panic)), failed, done);
    b.SetInsertPoint(failed);
    auto fatal = ctx.getOrDeclareFunction("ms_panic", llvm::FunctionType::get(b.getVoidTy(), {b.getPtrTy(), b.getInt32Ty()}, false));
    b.CreateCall(fatal, {b.CreateLoad(b.getPtrTy(), b.CreateStructGEP(layout, panic, 2)),
                         b.CreateLoad(b.getInt32Ty(), b.CreateStructGEP(layout, panic, 1))});
    b.CreateUnreachable();
    b.SetInsertPoint(done);
    if (value->getType()->isVoidTy()) b.CreateRetVoid();
    else b.CreateRet(value);
    return thunk;
}

llvm::Value* ASTGen::emitForeign(CallNode& node) {
    auto& b = context.Builder;
    const auto& op = node.ffiBuiltin;
    const auto& dl = context.TheModule->getDataLayout();
    if (op == "sizeof" || op == "alignof") {
        auto found = context.Structs.find(node.ffiType->toString());
        llvm::Type* type = found == context.Structs.end() ?
            context.getLLVMType(node.ffiType, context.TheContext) : found->second.type;
        uint64_t value = op == "sizeof" ? dl.getTypeAllocSize(type).getFixedValue() : dl.getABITypeAlign(type).value();
        return llvm::ConstantInt::get(b.getIntPtrTy(dl), value);
    }
    auto arg = node.arguments.front();
    if (op == "callback") return callbackThunk(context, *std::static_pointer_cast<IdentifierNode>(arg)->referencedFunction);
    if (op == "addr" && !context.Structs.count(arg->inferredType->toString())) {
        llvm::Value* slot;
        if (auto id = std::dynamic_pointer_cast<IdentifierNode>(arg)) slot = context.NamedValues.at(id->name);
        else {
            llvm::Type* type = nullptr;
            slot = Arrays::emitElementPtr(context, *std::static_pointer_cast<AccessExpression>(arg), type);
        }
        // Keep a first-class pointer distinct from a variable slot in loadValueIfPointer.
        return b.CreateFreeze(slot, "address");
    }
    auto p = Arrays::emitValue(context, arg, arg->inferredType);
    if (op == "addr") return p;
    if (op == "data") return arg->inferredType->toString() == "string" ? p : context.getArrayData(p);
    if (op == "ptrNull") return b.CreateIsNull(p);
    auto record = context.Structs.find(node.ffiType->toString());
    llvm::Type* type = record == context.Structs.end() ? context.getLLVMType(node.ffiType, context.TheContext) : record->second.type;
    if (op == "ptrAdd") {
        auto index = Arrays::emitValue(context, node.arguments[1], std::make_shared<SimpleTypeNode>("i32"));
        return b.CreateGEP(type, p, index);
    }
    auto function = b.GetInsertBlock()->getParent();
    auto fail = llvm::BasicBlock::Create(context.TheContext, "pointer.null", function);
    auto ok = llvm::BasicBlock::Create(context.TheContext, "pointer.ok", function);
    b.CreateCondBr(b.CreateIsNull(p), fail, ok);
    b.SetInsertPoint(fail);
    context.emitPanic("null pointer", node.line);
    b.SetInsertPoint(ok);
    if (record != context.Structs.end()) {
        auto bytes = dl.getTypeAllocSize(type).getFixedValue();
        if (op == "load") {
            auto copy = context.allocateObject(b.getInt64(bytes), record->second.hasReferences, "ffi.copy");
            b.CreateMemCpy(copy, llvm::Align(1), p, llvm::Align(1), bytes);
            return copy;
        }
        auto source = Arrays::emitValue(context, node.arguments[1], node.ffiType);
        b.CreateMemMove(p, llvm::Align(1), source, llvm::Align(1), bytes);
        return nullptr;
    }
    if (op == "load") return b.CreateAlignedLoad(type, p, llvm::Align(1));
    b.CreateAlignedStore(Arrays::emitValue(context, node.arguments[1], node.ffiType), p, llvm::Align(1));
    return nullptr;
}
