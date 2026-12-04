#include "gc/gc.hpp"
#include "vm.hpp"

#include <limits>
#include <mutex>
#include <stdexcept>
#include <type_traits>
#include <utility>

GC::GC(VM& vm)
    : vm(vm) {
}

void GC::setThreshold(std::size_t threshold) {
    if (threshold == 0) {
        throw std::invalid_argument(
            "GC threshold must be greater than zero"
        );
    }

    std::lock_guard<std::recursive_mutex> lock(
        vm.heap->mutex
    );

    vm.heap->gcThreshold = threshold;
}

void GC::setStressMode(bool enabled) {
    stressMode = enabled;
}

void GC::collect() {
    std::lock_guard<std::recursive_mutex> lock(
        vm.heap->mutex
    );

    if (vm.heap->vmCount > 1) {
        return;
    }

    vm.heap->objectMarks.assign(
        vm.heap->objects.size(),
        false
    );

    vm.heap->arrayMarks.assign(
        vm.heap->arrays.size(),
        false
    );

    markRoots();

    sweepObjects();
    sweepArrays();

    vm.heap->allocationsSinceGC = 0;
}

void GC::maybeCollect() {
    std::lock_guard<std::recursive_mutex> lock(
        vm.heap->mutex
    );

    if (
        stressMode ||
        vm.heap->allocationsSinceGC >= vm.heap->gcThreshold
    ) {
        collect();
    }
}

void GC::markRoots() {
    for (const auto& frame : vm.callStack) {
        for (const auto& value : frame.registers) {
            std::visit(
                [this](const auto& value) {
                    using T = std::decay_t<decltype(value)>;

                    if constexpr (
                        std::is_same_v<T, ObjectReference>
                    ) {
                        markObject(value.index);
                    }
                    else if constexpr (
                        std::is_same_v<T, ArrayReference>
                    ) {
                        markArray(value.index);
                    }
                },
                value
            );
        }
    }

    for (const auto& value : vm.globalValues) {
        std::visit(
            [this](const auto& value) {
                using T = std::decay_t<decltype(value)>;

                if constexpr (
                    std::is_same_v<T, ObjectReference>
                ) {
                    markObject(value.index);
                }
                else if constexpr (
                    std::is_same_v<T, ArrayReference>
                ) {
                    markArray(value.index);
                }
            },
            value
        );
    }

    std::lock_guard<std::mutex> threadsLock(
        vm.threadsMutex
    );

    for (const auto& [threadId, state] : vm.threads) {
        (void)threadId;

        if (
            state == nullptr ||
            !state->finished.load(
                std::memory_order_acquire
            )
        ) {
            continue;
        }

        std::visit(
            [this](const auto& value) {
                using T = std::decay_t<decltype(value)>;

                if constexpr (
                    std::is_same_v<T, ObjectReference>
                ) {
                    markObject(value.index);
                }
                else if constexpr (
                    std::is_same_v<T, ArrayReference>
                ) {
                    markArray(value.index);
                }
            },
            state->result
        );
    }
}

void GC::markObject(std::uint32_t index) {
    if (
        index >= vm.heap->objects.size() ||
        index >= vm.heap->objectAlive.size() ||
        index >= vm.heap->objectMarks.size() ||
        !vm.heap->objectAlive[index] ||
        vm.heap->objectMarks[index]
    ) {
        return;
    }

    vm.heap->objectMarks[index] = true;

    for (const auto& field : vm.heap->objects[index].fields) {
        std::visit(
            [this](const auto& value) {
                using T = std::decay_t<decltype(value)>;

                if constexpr (
                    std::is_same_v<T, ObjectReference>
                ) {
                    markObject(value.index);
                }
                else if constexpr (
                    std::is_same_v<T, ArrayReference>
                ) {
                    markArray(value.index);
                }
            },
            field
        );
    }
}

void GC::markArray(std::uint32_t index) {
    if (
        index >= vm.heap->arrays.size() ||
        index >= vm.heap->arrayAlive.size() ||
        index >= vm.heap->arrayMarks.size() ||
        !vm.heap->arrayAlive[index] ||
        vm.heap->arrayMarks[index]
    ) {
        return;
    }

    vm.heap->arrayMarks[index] = true;

    for (const auto& element : vm.heap->arrays[index].elements) {
        std::visit(
            [this](const auto& value) {
                using T = std::decay_t<decltype(value)>;

                if constexpr (
                    std::is_same_v<T, ObjectReference>
                ) {
                    markObject(value.index);
                }
                else if constexpr (
                    std::is_same_v<T, ArrayReference>
                ) {
                    markArray(value.index);
                }
            },
            element
        );
    }
}

void GC::sweepObjects() {
    for (
        std::uint32_t index = 0;
        index < vm.heap->objects.size();
        ++index
    ) {
        if (
            index >= vm.heap->objectAlive.size() ||
            !vm.heap->objectAlive[index]
        ) {
            continue;
        }

        if (vm.heap->objectMarks[index]) {
            continue;
        }

        vm.heap->objects[index] = ObjectInstance{};
        vm.heap->objectAlive[index] = false;

        vm.heap->freeObjectIndices.push_back(index);
    }
}

void GC::sweepArrays() {
    for (
        std::uint32_t index = 0;
        index < vm.heap->arrays.size();
        ++index
    ) {
        if (
            index >= vm.heap->arrayAlive.size() ||
            !vm.heap->arrayAlive[index]
        ) {
            continue;
        }

        if (vm.heap->arrayMarks[index]) {
            continue;
        }

        vm.heap->arrays[index] = ArrayInstance{};
        vm.heap->arrayAlive[index] = false;

        vm.heap->freeArrayIndices.push_back(index);
    }
}

std::uint32_t GC::allocateObject(
    std::uint16_t classId
) {
    std::lock_guard<std::recursive_mutex> lock(
        vm.heap->mutex
    );

    maybeCollect();

    ObjectInstance object;
    object.classId = classId;

    const auto& classInfo = vm.getClass(classId);

    object.fields.resize(
        classInfo.fields.size(),
        NullValue{}
    );

    std::uint32_t index;

    if (!vm.heap->freeObjectIndices.empty()) {
        index = vm.heap->freeObjectIndices.back();
        vm.heap->freeObjectIndices.pop_back();

        vm.heap->objects[index] = std::move(object);
        vm.heap->objectAlive[index] = true;
        vm.heap->objectMarks[index] = false;
    }
    else {
        if (
            vm.heap->objects.size() >=
            std::numeric_limits<std::uint32_t>::max()
        ) {
            throw std::runtime_error(
                "Object heap limit exceeded"
            );
        }

        index = static_cast<std::uint32_t>(
            vm.heap->objects.size()
        );

        vm.heap->objects.push_back(
            std::move(object)
        );

        vm.heap->objectAlive.push_back(true);
        vm.heap->objectMarks.push_back(false);
    }

    ++vm.heap->allocationsSinceGC;

    return index;
}

std::uint32_t GC::allocateArray(
    std::uint8_t elementType,
    std::size_t size
) {
    std::lock_guard<std::recursive_mutex> lock(
        vm.heap->mutex
    );

    maybeCollect();

    ArrayInstance array;

    array.elementType =
        static_cast<ValueType>(elementType);

    RegisterValue defaultValue = NullValue{};

    switch (array.elementType) {
        case ValueType::Byte:
            defaultValue = std::int8_t{0};
            break;

        case ValueType::UByte:
            defaultValue = std::uint8_t{0};
            break;

        case ValueType::Short:
            defaultValue = std::int16_t{0};
            break;

        case ValueType::UShort:
            defaultValue = std::uint16_t{0};
            break;

        case ValueType::Int:
            defaultValue = std::int32_t{0};
            break;

        case ValueType::UInt:
            defaultValue = std::uint32_t{0};
            break;

        case ValueType::Long:
            defaultValue = std::int64_t{0};
            break;

        case ValueType::ULong:
            defaultValue = std::uint64_t{0};
            break;

        case ValueType::Size:
            defaultValue = KirSize{0};
            break;

        case ValueType::USize:
            defaultValue = KirUSize{0};
            break;

        case ValueType::Float:
            defaultValue = 0.0;
            break;

        case ValueType::String:
            defaultValue = std::string{};
            break;

        case ValueType::Bool:
            defaultValue = false;
            break;

        case ValueType::Char:
            defaultValue = char32_t{0};
            break;

        case ValueType::Object:
        case ValueType::Array:
            defaultValue = NullValue{};
            break;
    }

    array.elements.resize(size, defaultValue);

    std::uint32_t index;

    if (!vm.heap->freeArrayIndices.empty()) {
        index = vm.heap->freeArrayIndices.back();
        vm.heap->freeArrayIndices.pop_back();

        vm.heap->arrays[index] = std::move(array);
        vm.heap->arrayAlive[index] = true;
        vm.heap->arrayMarks[index] = false;
    }
    else {
        if (
            vm.heap->arrays.size() >=
            std::numeric_limits<std::uint32_t>::max()
        ) {
            throw std::runtime_error(
                "Array heap limit exceeded"
            );
        }

        index = static_cast<std::uint32_t>(
            vm.heap->arrays.size()
        );

        vm.heap->arrays.push_back(
            std::move(array)
        );

        vm.heap->arrayAlive.push_back(true);
        vm.heap->arrayMarks.push_back(false);
    }

    ++vm.heap->allocationsSinceGC;

    return index;
}

void GC::reset() {
    std::lock_guard<std::recursive_mutex> lock(
        vm.heap->mutex
    );

    if (vm.heap->vmCount > 1) {
        return;
    }

    vm.heap->objects.clear();
    vm.heap->arrays.clear();

    vm.heap->objectAlive.clear();
    vm.heap->arrayAlive.clear();

    vm.heap->objectMarks.clear();
    vm.heap->arrayMarks.clear();

    vm.heap->freeObjectIndices.clear();
    vm.heap->freeArrayIndices.clear();

    vm.heap->allocationsSinceGC = 0;
}