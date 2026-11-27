#include "runtime.hpp"

#include <stdexcept>
#include <utility>

void registerRuntimeWriteOut(Runtime& runtime);
void registerRuntimeString(Runtime& runtime);
void registerRuntimeHash(Runtime& runtime);
void registerRuntimeInt(Runtime& runtime);
void registerRuntimeLong(Runtime& runtime);
void registerRuntimeByte(Runtime& runtime);
void registerRuntimeShort(Runtime& runtime);
void registerRuntimeBuffer(Runtime& runtime);
void registerRuntimeChar(Runtime& runtime);
void registerRuntimeFloat(Runtime& runtime);
void registerRuntimeInput(Runtime& runtime);
void registerRuntimeFile(Runtime& runtime);
void registerRuntimeEnv(Runtime& runtime);
void registerRuntimeSystem(Runtime& runtime);
void registerRuntimeObject(Runtime& runtime);
void registerRuntimeRandom(Runtime& runtime);
void registerRuntimeTime(Runtime& runtime);
void registerRuntimeDate(Runtime& runtime);
void registerRuntimeThread(Runtime& runtime);
void registerRuntimeUUID(Runtime& runtime);
void registerRuntimeRegex(Runtime& runtime);
void registerRuntimeZip(Runtime& runtime);
void registerRuntimeGzip(Runtime& runtime);
void registerRuntimeTar(Runtime& runtime);
void registerRuntimeHttp(Runtime& runtime);
void registerRuntimeURL(Runtime& runtime);
void registerRuntimeTCP(Runtime& runtime);
void registerRuntimeUDP(Runtime& runtime);
void registerRuntimeDNS(Runtime& runtime);
void registerRuntimeBufferedStream(Runtime& runtime);
void registerRuntimeNumericConversion(Runtime& runtime);

Runtime::Runtime() {
    registerRuntimeWriteOut(*this);
    registerRuntimeString(*this);
    registerRuntimeHash(*this);
    registerRuntimeInt(*this);
    registerRuntimeLong(*this);
    registerRuntimeByte(*this);
    registerRuntimeShort(*this);
    registerRuntimeBuffer(*this);
    registerRuntimeChar(*this);
    registerRuntimeFloat(*this);
    registerRuntimeInput(*this);
    registerRuntimeFile(*this);
    registerRuntimeEnv(*this);
    registerRuntimeSystem(*this);
    registerRuntimeObject(*this);
    registerRuntimeRandom(*this);
    registerRuntimeTime(*this);
    registerRuntimeDate(*this);
    registerRuntimeThread(*this);
    registerRuntimeUUID(*this);
    registerRuntimeRegex(*this);
    registerRuntimeZip(*this);
    registerRuntimeGzip(*this);
    registerRuntimeTar(*this);
    registerRuntimeHttp(*this);
    registerRuntimeURL(*this);
    registerRuntimeTCP(*this);
    registerRuntimeUDP(*this);
    registerRuntimeDNS(*this);
    registerRuntimeBufferedStream(*this);
    registerRuntimeNumericConversion(*this);
}

RegisterValue Runtime::invoke(
    VM& vm,
    const std::string& name,
    const std::vector<RegisterValue>& arguments
) const {
    auto it = functions.find(name);

    if (it == functions.end()) {
        throw std::runtime_error(
            "Unknown runtime function: " + name
        );
    }

    return it->second(vm, arguments);
}

void Runtime::registerFunction(
    const std::string& name,
    RuntimeFunction function
) {
    if (name.empty()) {
        throw std::runtime_error(
            "Runtime function name cannot be empty"
        );
    }

    if (!function) {
        throw std::runtime_error(
            "Runtime function cannot be empty"
        );
    }

    auto [it, inserted] =
        functions.emplace(name, std::move(function));

    if (!inserted) {
        throw std::runtime_error(
            "Runtime function already registered: " + name
        );
    }
}
