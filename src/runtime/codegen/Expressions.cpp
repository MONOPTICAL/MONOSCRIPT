#include "../headers/CodeGenHandlers.h"
#include "../headers/ASTVisitors.h"
#include "../headers/TOMLstd.h"
#include "../../loader/headers/loader.h"
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Type.h>
#include <llvm/IR/DerivedTypes.h>
#include <string>
#include <vector>

// Целочисленное деление на ноль останавливает программу с понятным сообщением
static void emitDivisionByZeroCheck(CodeGenContext& context, llvm::Value* divisor, int line) {
    llvm::Function* function = context.Builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* errorBlock = llvm::BasicBlock::Create(context.TheContext, "div.zero", function);
    llvm::BasicBlock* okBlock = llvm::BasicBlock::Create(context.TheContext, "div.ok", function);

    llvm::Value* isZero = context.Builder.CreateICmpEQ(
        divisor, llvm::ConstantInt::get(divisor->getType(), 0), "is_zero_check"
    );
    context.Builder.CreateCondBr(isZero, errorBlock, okBlock);

    context.Builder.SetInsertPoint(errorBlock);
    context.emitPanic("division by zero", line);

    context.Builder.SetInsertPoint(okBlock);
}

// Самое маленькое число, делённое на -1, не помещается в свой тип, а для LLVM это неопределённое поведение
static void emitDivisionOverflowCheck(CodeGenContext& context, llvm::Value* dividend, llvm::Value* divisor, int line) {
    auto* type = llvm::cast<llvm::IntegerType>(dividend->getType());

    llvm::Function* function = context.Builder.GetInsertBlock()->getParent();
    llvm::BasicBlock* errorBlock = llvm::BasicBlock::Create(context.TheContext, "div.overflow", function);
    llvm::BasicBlock* okBlock = llvm::BasicBlock::Create(context.TheContext, "div.safe", function);

    llvm::Value* isMin = context.Builder.CreateICmpEQ(dividend, llvm::ConstantInt::get(type, llvm::APInt::getSignedMinValue(type->getBitWidth())));
    llvm::Value* isMinusOne = context.Builder.CreateICmpEQ(divisor, llvm::ConstantInt::getSigned(type, -1));
    context.Builder.CreateCondBr(context.Builder.CreateAnd(isMin, isMinusOne), errorBlock, okBlock);

    context.Builder.SetInsertPoint(errorBlock);
    context.emitPanic("integer overflow", line);

    context.Builder.SetInsertPoint(okBlock);
}

// Целая степень быстрым возведением: O(log n) умножений. Переполнение заворачивается, как у *
static llvm::Value* emitIntegerPow(CodeGenContext& context, llvm::Value* base, llvm::Value* exponent, int line, bool isUnsigned) {
    auto& builder = context.Builder;
    auto* type = base->getType();
    // i1 это 0 или 1: x ** 0 = 1, x ** 1 = x
    if (type->isIntegerTy(1))
        return builder.CreateSelect(exponent, base, llvm::ConstantInt::get(type, 1), "powtmp_bool");

    llvm::Function* function = builder.GetInsertBlock()->getParent();
    auto* start = llvm::BasicBlock::Create(context.TheContext, "pow.start", function);
    if (isUnsigned) builder.CreateBr(start); // степень без знака не бывает отрицательной
    else {
        auto* negative = llvm::BasicBlock::Create(context.TheContext, "pow.negative", function);
        builder.CreateCondBr(builder.CreateICmpSLT(exponent, llvm::ConstantInt::get(type, 0)), negative, start);
        builder.SetInsertPoint(negative);
        context.emitPanic("negative exponent in integer power", line);
    }

    builder.SetInsertPoint(start);
    auto* loop = llvm::BasicBlock::Create(context.TheContext, "pow.loop", function);
    auto* body = llvm::BasicBlock::Create(context.TheContext, "pow.body", function);
    auto* done = llvm::BasicBlock::Create(context.TheContext, "pow.done", function);
    builder.CreateBr(loop);

    builder.SetInsertPoint(loop);
    auto* result = builder.CreatePHI(type, 2, "pow.result");
    auto* square = builder.CreatePHI(type, 2, "pow.base");
    auto* rest = builder.CreatePHI(type, 2, "pow.exp");
    result->addIncoming(llvm::ConstantInt::get(type, 1), start);
    square->addIncoming(base, start);
    rest->addIncoming(exponent, start);
    builder.CreateCondBr(builder.CreateICmpEQ(rest, llvm::ConstantInt::get(type, 0)), done, body);

    builder.SetInsertPoint(body);
    auto* odd = builder.CreateTrunc(rest, builder.getInt1Ty(), "pow.odd");
    auto* nextResult = builder.CreateSelect(odd, builder.CreateMul(result, square), result);
    result->addIncoming(nextResult, body);
    square->addIncoming(builder.CreateMul(square, square), body);
    rest->addIncoming(builder.CreateLShr(rest, 1), body);
    builder.CreateBr(loop);

    builder.SetInsertPoint(done);
    return result;
}

llvm::Value* Expressions::handleBinaryOperation(CodeGenContext& context, BinaryOpNode& node, llvm::Value* left, llvm::Value* right) {
    left = TypeConversions::loadValueIfPointer(context, left, "left");
    right = TypeConversions::loadValueIfPointer(context, right, "right");

#if DEBUG
    std::cerr << "Left operand type: ";
    left->getType()->print(llvm::errs());
    std::cerr << "\nRight operand type: ";
    right->getType()->print(llvm::errs());
    std::cerr << "\nOperation: " << node.op << "\n";
#endif

    // Приведение типов
    if (node.left->implicitCastTo) {
        left = TypeConversions::applyImplicitCast(context, left, node.left->implicitCastTo, "left", TypeConversions::isUnsignedNode(node.left));
    }
    
    if (node.right->implicitCastTo) {
        right = TypeConversions::applyImplicitCast(context, right, node.right->implicitCastTo, "right", TypeConversions::isUnsignedNode(node.right));
    }
    
    if (node.op == "ptrdiff") {
        auto ptr = std::static_pointer_cast<GenericTypeNode>(node.left->inferredType);
        auto element = ptr->typeParameters.front();
        auto record = context.Structs.find(element->toString());
        auto type = record == context.Structs.end() ? context.getLLVMType(element, context.TheContext) : record->second.type;
        auto& b = context.Builder;
        auto diff = b.CreatePtrDiff(type, left, right);
        return b.CreateIntCast(diff, b.getIntPtrTy(context.TheModule->getDataLayout()), true);
    }

    // Семантика приводит не всё: элемент массива или вызов могут прийти с другим типом.
    // Через convertValueToType, чтобы i1 расширялся как 0 или 1
    if (left->getType() != right->getType()) {
        if (left->getType()->isIntegerTy() && right->getType()->isIntegerTy()) {
            if (left->getType()->getIntegerBitWidth() > right->getType()->getIntegerBitWidth())
                right = TypeConversions::convertValueToType(context, right, left->getType(), "implicit_cast_right", TypeConversions::isUnsignedNode(node.right));
            else
                left = TypeConversions::convertValueToType(context, left, right->getType(), "implicit_cast_left", TypeConversions::isUnsignedNode(node.left));
        } else if (left->getType()->isFloatTy() && right->getType()->isDoubleTy()) {
            left = TypeConversions::convertValueToType(context, left, right->getType(), "implicit_cast_left");
        } else if (left->getType()->isDoubleTy() && right->getType()->isFloatTy()) {
            right = TypeConversions::convertValueToType(context, right, left->getType(), "implicit_cast_right");
        } else if (left->getType()->isIntegerTy() && right->getType()->isFloatingPointTy()) {
            left = TypeConversions::convertValueToType(context, left, right->getType(), "implicit_cast_left");
        } else if (left->getType()->isFloatingPointTy() && right->getType()->isIntegerTy()) {
            right = TypeConversions::convertValueToType(context, right, left->getType(), "implicit_cast_right");
        }
    }

    if (node.op == "add" || node.op == "fadd") {
        if (left->getType()->isFloatingPointTy() || right->getType()->isFloatingPointTy()) {
            // Приводим оба операнда к типу float, если один из них float
            if (left->getType()->isIntegerTy()) {
                left = context.Builder.CreateSIToFP(left, llvm::Type::getFloatTy(context.TheContext), "int_to_float_left");
            }
            if (right->getType()->isIntegerTy()) {
                right = context.Builder.CreateSIToFP(right, llvm::Type::getFloatTy(context.TheContext), "int_to_float_right");
            }
            return context.Builder.CreateFAdd(left, right, "addtmp_float");
        } else {
            return context.Builder.CreateAdd(left, right, "addtmp_int");
        }
    } 
    else if (node.op == "sub" || node.op == "fsub") {
        if (left->getType()->isFloatingPointTy() || right->getType()->isFloatingPointTy()) {
            if (left->getType()->isIntegerTy()) {
                left = context.Builder.CreateSIToFP(left, llvm::Type::getFloatTy(context.TheContext), "int_to_float_left");
            }
            if (right->getType()->isIntegerTy()) {
                right = context.Builder.CreateSIToFP(right, llvm::Type::getFloatTy(context.TheContext), "int_to_float_right");
            }
            return context.Builder.CreateFSub(left, right, "subtmp_float");
        } else {
            return context.Builder.CreateSub(left, right, "subtmp_int");
        }
    } 
    else if (node.op == "mul" || node.op == "fmul") {
        if (left->getType()->isFloatingPointTy() || right->getType()->isFloatingPointTy()) {
            if (left->getType()->isIntegerTy()) {
                left = context.Builder.CreateSIToFP(left, llvm::Type::getFloatTy(context.TheContext), "int_to_float_left");
            }
            if (right->getType()->isIntegerTy()) {
                right = context.Builder.CreateSIToFP(right, llvm::Type::getFloatTy(context.TheContext), "int_to_float_right");
            }
            return context.Builder.CreateFMul(left, right, "multmp_float");
        } else {
            return context.Builder.CreateMul(left, right, "multmp_int");
        }
    } 
    else if (node.op == "udiv" || node.op == "urem") {
        emitDivisionByZeroCheck(context, right, node.line);
        if (node.op == "udiv") return context.Builder.CreateUDiv(left, right, "udivtmp");
        return context.Builder.CreateURem(left, right, "uremtmp");
    }
    else if (node.op == "sdiv" || node.op == "fdiv") {
        if (left->getType()->isFloatingPointTy() || right->getType()->isFloatingPointTy()) {
            // Обработка float деления...
            if (left->getType()->isIntegerTy()) {
                left = context.Builder.CreateSIToFP(left, llvm::Type::getFloatTy(context.TheContext), "int_to_float_left");
            }
            if (right->getType()->isIntegerTy()) {
                right = context.Builder.CreateSIToFP(right, llvm::Type::getFloatTy(context.TheContext), "int_to_float_right");
            }
            return context.Builder.CreateFDiv(left, right, "divtmp_float");
        } else {
            emitDivisionByZeroCheck(context, right, node.line);
            // i1 это 0 или 1: со знаком истина была бы -1, и 1 / 1 считалось бы переполнением
            if (left->getType()->isIntegerTy(1))
                return context.Builder.CreateUDiv(left, right, "divtmp_bool");
            emitDivisionOverflowCheck(context, left, right, node.line);
            return context.Builder.CreateSDiv(left, right, "divtmp_int");
        }
    }
    else if (node.op == "srem" || node.op == "frem") {
        if (left->getType()->isFloatingPointTy() || right->getType()->isFloatingPointTy()) {
            if (left->getType()->isIntegerTy()) {
                left = context.Builder.CreateSIToFP(left, llvm::Type::getFloatTy(context.TheContext), "int_to_float_left");
            }
            if (right->getType()->isIntegerTy()) {
                right = context.Builder.CreateSIToFP(right, llvm::Type::getFloatTy(context.TheContext), "int_to_float_right");
            }
            return context.Builder.CreateFRem(left, right, "remtmp_float");
        } else {
            emitDivisionByZeroCheck(context, right, node.line);
            if (left->getType()->isIntegerTy(1))
                return context.Builder.CreateURem(left, right, "remtmp_bool");
            // Остаток от деления на -1 всегда 0, а srem на нём для самого маленького числа это неопределённое поведение.
            // На 1 остаток тоже 0, поэтому просто подменяем делитель
            llvm::Value* isMinusOne = context.Builder.CreateICmpEQ(right, llvm::ConstantInt::getSigned(right->getType(), -1));
            llvm::Value* safeDivisor = context.Builder.CreateSelect(isMinusOne, llvm::ConstantInt::get(right->getType(), 1), right, "safe_divisor");
            return context.Builder.CreateSRem(left, safeDivisor, "remtmp_int");
        }
    } 
    else if (node.op == "band") return context.Builder.CreateAnd(left, right, "andtmp");
    else if (node.op == "bor") return context.Builder.CreateOr(left, right, "ortmp");
    else if (node.op == "xor") return context.Builder.CreateXor(left, right, "xortmp");
    else if (node.op == "shl" || node.op == "shr" || node.op == "lshr") {
        // Сдвиг на ширину типа и больше в LLVM это poison: останавливаем программу, как при делении на ноль
        auto* type = left->getType();
        llvm::Function* function = context.Builder.GetInsertBlock()->getParent();
        auto* bad = llvm::BasicBlock::Create(context.TheContext, "shift.bad", function);
        auto* ok = llvm::BasicBlock::Create(context.TheContext, "shift.ok", function);
        auto* width = llvm::ConstantInt::get(type, type->getIntegerBitWidth());
        context.Builder.CreateCondBr(context.Builder.CreateICmpUGE(right, width), bad, ok); // отрицательное без знака огромное
        context.Builder.SetInsertPoint(bad);
        context.emitPanic("shift amount out of range", node.line);
        context.Builder.SetInsertPoint(ok);
        if (node.op == "shl") return context.Builder.CreateShl(left, right, "shltmp");
        if (node.op == "lshr") return context.Builder.CreateLShr(left, right, "lshrtmp");
        return context.Builder.CreateAShr(left, right, "shrtmp");
    }
    else if (node.op == "ipow" || node.op == "upow" || node.op == "fpow") {
        if (left->getType()->isFloatingPointTy())
            return context.Builder.CreateBinaryIntrinsic(llvm::Intrinsic::pow, left, right, nullptr, "powtmp_float");
        return emitIntegerPow(context, left, right, node.line, node.op == "upow");
    }
    else if (node.op == "scat") {
        std::string TOML_path = loader::findTomlPath();
        if (TOML_path.empty()) {
#if DEBUG
            std::cerr << "Warning: Не удалось найти путь к TOML-файлу" << std::endl;
#endif
            return nullptr;
        }

        // Конкатенация строк через вызов функции из стандартной библиотеки
        llvm::Function* concatFunc = declareFunctionFromTOML("scat", context.TheModule.get(), 
                                                         context.TheContext, TOML_path);
        if (!concatFunc) {
#if DEBUG
            std::cerr << "Warning: Функция scat не найдена в стандартной библиотеке" << std::endl;
#endif
            return nullptr;
        }
        std::vector<llvm::Value*> args = {left, right};
        return context.emitCall(concatFunc, args, "concat_result");
    }
    else if (node.op == "and") {
        return context.Builder.CreateAnd(left, right, "andtmp");
    }
    else if (node.op == "or") {
        return context.Builder.CreateOr(left, right, "ortmp");
    }
    else if (node.op.starts_with("strcmp_")) {
        // Сравнение строк: strcmp из libc, результат сравниваем с нулём
        llvm::Type* i32Type = llvm::Type::getInt32Ty(context.TheContext);
        llvm::FunctionCallee strcmpFunc = context.TheModule->getOrInsertFunction(
            "strcmp", i32Type, left->getType(), right->getType()
        );
        llvm::Value* compared = context.Builder.CreateCall(strcmpFunc, {left, right}, "strcmp_result");

        llvm::CmpInst::Predicate predicate;
        if (node.op == "strcmp_eq") predicate = llvm::CmpInst::ICMP_EQ;
        else if (node.op == "strcmp_ne") predicate = llvm::CmpInst::ICMP_NE;
        else if (node.op == "strcmp_slt") predicate = llvm::CmpInst::ICMP_SLT;
        else if (node.op == "strcmp_sgt") predicate = llvm::CmpInst::ICMP_SGT;
        else if (node.op == "strcmp_sle") predicate = llvm::CmpInst::ICMP_SLE;
        else if (node.op == "strcmp_sge") predicate = llvm::CmpInst::ICMP_SGE;
        else return nullptr;

        return context.Builder.CreateICmp(predicate, compared, llvm::ConstantInt::get(i32Type, 0), "cmptmp");
    }
    else if (node.op.starts_with("icmp")) {
        // Сравнение
        llvm::CmpInst::Predicate predicate;
        if (node.op == "icmp_eq") 
        { // ==
            predicate = llvm::CmpInst::ICMP_EQ;
        } 
        else if (node.op == "icmp_ne") 
        { // !=
            predicate = llvm::CmpInst::ICMP_NE;
        } 
        else if (node.op == "icmp_slt") 
        { // <
            predicate = llvm::CmpInst::ICMP_SLT;
        } 
        else if (node.op == "icmp_sgt") 
        { // >
            predicate = llvm::CmpInst::ICMP_SGT;
        } 
        else if (node.op == "icmp_sge") 
        { // >=
            predicate = llvm::CmpInst::ICMP_SGE;
        } 
        else if (node.op == "icmp_sle") 
        { // <=
            predicate = llvm::CmpInst::ICMP_SLE;
        } 
        else if (node.op == "icmp_ult") predicate = llvm::CmpInst::ICMP_ULT;
        else if (node.op == "icmp_ugt") predicate = llvm::CmpInst::ICMP_UGT;
        else if (node.op == "icmp_ule") predicate = llvm::CmpInst::ICMP_ULE;
        else if (node.op == "icmp_uge") predicate = llvm::CmpInst::ICMP_UGE;
        else 
        {
#if DEBUG
            std::cerr << "Warning: Неизвестная операция сравнения: " << node.op << std::endl;
#endif
            return nullptr;
        }
        
        return context.Builder.CreateICmp(predicate, left, right, "cmptmp");
    }
    else if (node.op.starts_with("fcmp_")) {
        // Сравнение с плавающей точкой, семантика выдаёт те же суффиксы, что и для целых
        llvm::CmpInst::Predicate predicate;
        if (node.op == "fcmp_eq") predicate = llvm::CmpInst::FCMP_OEQ;
        else if (node.op == "fcmp_ne") predicate = llvm::CmpInst::FCMP_UNE;
        else if (node.op == "fcmp_slt") predicate = llvm::CmpInst::FCMP_OLT;
        else if (node.op == "fcmp_sgt") predicate = llvm::CmpInst::FCMP_OGT;
        else if (node.op == "fcmp_sle") predicate = llvm::CmpInst::FCMP_OLE;
        else if (node.op == "fcmp_sge") predicate = llvm::CmpInst::FCMP_OGE;
        else return nullptr;

        return context.Builder.CreateFCmp(predicate, left, right, "cmptmp");
    }
#if DEBUG    
    std::cerr << "Warning: Неизвестная бинарная операция: " << node.op << std::endl;
#endif
    return nullptr;
}

llvm::Value* Expressions::handleUnaryOperation(CodeGenContext& context, UnaryOpNode& node, llvm::Value* operand) {
    operand = TypeConversions::loadValueIfPointer(context, operand, "operand");

    if (node.operand->implicitCastTo) {
        operand = TypeConversions::applyImplicitCast(context, operand, node.operand->implicitCastTo, "operand", TypeConversions::isUnsignedNode(node.operand));
    }
    
    // x->T: у char байт без знака, у остальных знак берётся из типа до каста
    if (node.op == "cast") {
        const auto from = node.operand->implicitCastTo ? node.operand->implicitCastTo : node.operand->inferredType;
        const bool isUnsigned = from && (isUnsignedTypeName(from->toString()) || from->toString() == "char");
        return TypeConversions::applyImplicitCast(context, operand, node.castType, "cast", isUnsigned);
    }

    // r?: propagate an error using the caller's result layout; unwrap on success.
    if (node.op == "try") {
        auto sourceLayout = context.getResultStruct(node.operand->inferredType);
        auto destinationLayout = context.getResultStruct(context.CurrentReturnType);
        auto function = context.Builder.GetInsertBlock()->getParent();
        auto okBlock = llvm::BasicBlock::Create(context.TheContext, "try.ok", function);
        auto errorBlock = llvm::BasicBlock::Create(context.TheContext, "try.error", function);
        auto ok = context.Builder.CreateLoad(context.Builder.getInt8Ty(),
            context.Builder.CreateStructGEP(sourceLayout, operand, 0));
        context.Builder.CreateCondBr(context.Builder.CreateICmpNE(ok, context.Builder.getInt8(0)), okBlock, errorBlock);
        context.Builder.SetInsertPoint(errorBlock);
        auto code = context.Builder.CreateLoad(context.Builder.getInt32Ty(), context.Builder.CreateStructGEP(sourceLayout, operand, 1));
        auto error = context.Builder.CreateLoad(context.Builder.getPtrTy(), context.Builder.CreateStructGEP(sourceLayout, operand, 2));
        llvm::Value* fallback = nullptr;
        llvm::BasicBlock* fallbackEnd = nullptr;
        llvm::BasicBlock* merge = nullptr;
        if (node.fallback) {
            fallback = Arrays::emitValue(context, node.fallback, node.inferredType);
            fallbackEnd = context.Builder.GetInsertBlock();
            merge = llvm::BasicBlock::Create(context.TheContext, "try.merge", function);
            context.Builder.CreateBr(merge);
        } else if (node.errorBody) {
            auto names = context.NamedValues;
            auto slot = context.createEntryAlloca(context.Builder.getPtrTy(), "error");
            context.Builder.CreateStore(operand, slot);
            context.NamedValues["error"] = slot;
            ASTGen gen(context);
            node.errorBody->accept(gen);
            context.NamedValues = names;
            if (!context.Builder.GetInsertBlock()->getTerminator()) context.Builder.CreateUnreachable();
        } else if (!context.ResultHandlers.empty()) {
            const auto handler = context.ResultHandlers.back();
            context.Builder.CreateStore(operand, handler.slot);
            context.Builder.CreateBr(handler.block);
        } else {
        auto size = context.TheModule->getDataLayout().getTypeAllocSize(destinationLayout);
        auto propagated = context.allocateObject(context.Builder.getInt64(size), true, "propagated_error");
        context.Builder.CreateStore(context.Builder.getInt8(0), context.Builder.CreateStructGEP(destinationLayout, propagated, 0));
        context.Builder.CreateStore(code, context.Builder.CreateStructGEP(destinationLayout, propagated, 1));
        context.Builder.CreateStore(error, context.Builder.CreateStructGEP(destinationLayout, propagated, 2));
        context.emitReturn(propagated);
        }
        context.Builder.SetInsertPoint(okBlock);
        if (node.inferredType->toString() == "void") return nullptr;
        auto value = context.Builder.CreateLoad(context.getLLVMType(node.inferredType, context.TheContext),
            context.Builder.CreateStructGEP(sourceLayout, operand, 3), "unwrapped");
        if (!merge) return value;
        auto successEnd = context.Builder.GetInsertBlock();
        context.Builder.CreateBr(merge);
        context.Builder.SetInsertPoint(merge);
        auto phi = context.Builder.CreatePHI(value->getType(), 2, "try.value");
        phi->addIncoming(value, successEnd);
        phi->addIncoming(fallback, fallbackEnd);
        return phi;
    }

    // ?r: байт ok объекта result
    if (node.op == "nullcheck") {
        llvm::StructType* layout = context.getResultStruct(node.operand->inferredType);
        llvm::Value* ok = context.Builder.CreateLoad(context.Builder.getInt8Ty(), context.Builder.CreateStructGEP(layout, operand, 0), "ok");
        return context.Builder.CreateICmpNE(ok, context.Builder.getInt8(0), "is_ok");
    }

    if (node.op == "neg") {  // Унарный минус
        if (operand->getType()->isFloatingPointTy()) {
            return context.Builder.CreateFNeg(operand, "negtmp");
        } else if (operand->getType()->isIntegerTy()) {
            return context.Builder.CreateNeg(operand, "negtmp");
        } else {
#if DEBUG
            std::cerr << "Warning: Неподдерживаемый тип для унарного минуса" << std::endl;
#endif
            return nullptr;
        }
    } 
    else if (node.op == "bnot") {
        return context.Builder.CreateNot(operand, "bnottmp");
    }
    else if (node.op == "not") {  // Логическое отрицание
        if (operand->getType()->isIntegerTy(1)) {  // boolean
            return context.Builder.CreateNot(operand, "nottmp");
        } else if (operand->getType()->isIntegerTy()) {
            // Сначала преобразуем к bool (ненулевое -> true)
            llvm::Value* boolValue = context.Builder.CreateICmpNE(
                operand, 
                llvm::ConstantInt::get(operand->getType(), 0),
                "to_bool"
            );
            return context.Builder.CreateNot(boolValue, "nottmp");
        } else {
#if DEBUG
            std::cerr << "Warning: Неподдерживаемый тип для логического отрицания" << std::endl;
#endif
            return nullptr;
        }
    }

#if DEBUG
    std::cerr << "Warning: Неизвестная унарная операция: " << node.op << std::endl;
#endif

    return nullptr;
}