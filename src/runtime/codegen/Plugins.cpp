#include "../headers/CodeGenContext.h"
#include "../../CLI/headers/plugin.h"
#include "../../loader/headers/project.h"
#include <fstream>
#include <iterator>
#include <stdexcept>

// Байты .wasm вшиваются в программу. Поэтому готовой программе файл плагина уже не нужен,
// и подменить его после сборки нельзя.
static llvm::GlobalVariable* embedPlugin(CodeGenContext& context, const std::string& path, const std::string& library) {
    const std::string name = "__ms_plugin." + path;
    auto module = context.TheModule.get();
    if (auto existing = module->getGlobalVariable(name, true)) return existing; // у плагина несколько функций

    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Plugin " + path + " not found. Build it: ms plugin build FILE.ms your_code.c, where FILE.ms declares \"" + library + "\"");
    const std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    auto data = llvm::ConstantDataArray::getString(context.TheContext, bytes, false);
    return new llvm::GlobalVariable(*module, data->getType(), true, llvm::GlobalValue::PrivateLinkage, data, name);
}

// Функция плагина для остального кодгена обычная: аргументы языка на входе, result<T> на выходе.
// Внутри она складывает аргументы в байты и зовёт MonoVM через рантайм, см. mono/std/core/plugin.d
llvm::Function* declarePlugin(CodeGenContext& context, const FunctionNode& node, llvm::FunctionType* type, const std::string& symbol) {
    auto wasm = embedPlugin(context, node.pluginPath, node.foreignLibrary);
    const std::string exportName = pluginExportName(node);

    // Имена экспортов лежат в .wasm открытым текстом. Нет имени с такой сигнатурой, значит
    // объявление поменяли, а плагин не пересобрали, или его собрал старый ms. Лучше сказать сейчас, чем при запуске
    if (llvm::cast<llvm::ConstantDataArray>(wasm->getInitializer())->getRawDataValues().find(exportName) == llvm::StringRef::npos)
        throw std::runtime_error("Plugin " + node.pluginPath + " has no function " + exportName.substr(exportName.find(':') + 1) + ". Rebuild it: ms plugin build");

    auto function = llvm::Function::Create(type, llvm::Function::InternalLinkage, symbol, context.TheModule.get());
    llvm::IRBuilder<> b(llvm::BasicBlock::Create(context.TheContext, "entry", function));
    auto ptr = b.getPtrTy();
    auto i32 = b.getInt32Ty();
    auto i64 = b.getInt64Ty();
    auto runtime = [&](const char* name, llvm::Type* result, std::vector<llvm::Type*> args) {
        return context.getOrDeclareFunction(name, llvm::FunctionType::get(result, args, false));
    };

    auto input = b.CreateCall(runtime("ms_plugin_begin", ptr, {i32}), {b.getInt32(node.parameters.size())});
    for (unsigned i = 0; i < node.parameters.size(); ++i) {
        const auto& parameter = node.parameters[i].first;
        llvm::Value* value = function->getArg(i);
        if (const auto array = std::dynamic_pointer_cast<GenericTypeNode>(parameter)) { // array<число>, другое семантика не пустит
            auto element = context.getLLVMType(array->typeParameters.front(), context.TheContext);
            b.CreateCall(runtime("ms_plugin_array", b.getVoidTy(), {ptr, ptr, i32}),
                         {input, value, b.getInt32(context.TheModule->getDataLayout().getTypeAllocSize(element).getFixedValue())});
        } else if (parameter->toString() == "string") b.CreateCall(runtime("ms_plugin_string", b.getVoidTy(), {ptr, ptr}), {input, value});
        else {
            // Дробное число передаём теми же битами, обёртка возьмёт из них нужное число байт
            if (value->getType()->isFloatingPointTy()) value = b.CreateBitCast(value, b.getIntNTy(value->getType()->getPrimitiveSizeInBits()));
            b.CreateCall(runtime("ms_plugin_number", b.getVoidTy(), {ptr, i64}), {input, b.CreateZExt(value, i64)});
        }
    }

    // Что ждём в ответ, числа те же, что в ms_plugin_call
    auto answer = std::static_pointer_cast<GenericTypeNode>(node.returnType)->typeParameters.front();
    const std::string name = answer->toString();
    const int kind = name == "void" ? 0 : name == "string" ? 1
                   : 10 + static_cast<int>(context.getLLVMType(answer, context.TheContext)->getPrimitiveSizeInBits() / 8);

    std::vector<llvm::Type*> invokeArgs = {ptr, i64, ptr, ptr, i32, ptr, ptr, ptr, i32};
    auto invoke = runtime("ms_monovm_invoke", i32, invokeArgs);
    auto call = runtime("ms_plugin_call", ptr, {ptr, ptr, ptr, i64, ptr, i32, i32});
    const uint32_t memory = project::pluginMemory(node.pluginPath).mib;
    const uint64_t size = wasm->getValueType()->getArrayNumElements();
    b.CreateRet(b.CreateCall(call, {input, invoke, wasm, b.getInt64(size), b.CreateGlobalString(exportName), b.getInt32(kind), b.getInt32(memory)}));
    return function;
}
