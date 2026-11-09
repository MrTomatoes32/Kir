#include "gc/gc.hpp"
#include "vm.hpp"

#include <limits>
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

    gcThreshold = threshold;
}

void GC::setStressMode(bool enabled) {
    stressMode = enabled;
}

void GC::collect() {
    objectMarks.assign(vm.objects.size(), false);
    arrayMarks.assign(vm.arrays.size(), false);

    markRoots();

    sweepObjects();
    sweepArrays();

    allocationsSinceGC = 0;
}

void GC::maybeCollect() {
    if (
        stressMode ||
        allocationsSinceGC >= gcThreshold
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
}

void GC::markObject(std::uint32_t index) {
    if (
        index >= vm.objects.size() ||
        index >= objectAlive.size() ||
        !objectAlive[index] ||
        objectMarks[index]
    ) {
        return;
    }

    objectMarks[index] = true;

    for (const auto& field : vm.objects[index].fields) {
        std::visit(
            [this](const auto& value) {
                using T = std::decay_t<decltype(value)>;

                if constexpr (std::is_same_v<T, ObjectReference>) {
                    markObject(value.index);
                } else if constexpr (std::is_same_v<T, ArrayReference>) {
                    markArray(value.index);
                }
            },
            field
        );
    }
}

void GC::markArray(std::uint32_t index) {
    if (
        index >= vm.arrays.size() ||
        index >= arrayAlive.size() ||
        !arrayAlive[index] ||
        arrayMarks[index]
    ) {
        return;
    }

    arrayMarks[index] = true;

    for (const auto& element : vm.arrays[index].elements) {
        std::visit(
            [this](const auto& value) {
                using T = std::decay_t<decltype(value)>;

                if constexpr (std::is_same_v<T, ObjectReference>) {
                    markObject(value.index);
                } else if constexpr (std::is_same_v<T, ArrayReference>) {
                    markArray(value.index);
                }
            },
            element
        );
    }
}

void GC::sweepObjects() {
    for (std::uint32_t index = 0; index < vm.objects.size(); ++index) {
        if (!objectAlive[index]) {
            continue;
        }

        if (objectMarks[index]) {
            continue;
        }

        vm.objects[index] = ObjectInstance{};
        objectAlive[index] = false;

        freeObjectIndices.push_back(index);
    }
}

void GC::sweepArrays() {
    for (std::uint32_t index = 0; index < vm.arrays.size(); ++index) {
        if (!arrayAlive[index]) {
            continue;
        }

        if (arrayMarks[index]) {
            continue;
        }

        vm.arrays[index] = ArrayInstance{};
        arrayAlive[index] = false;

        freeArrayIndices.push_back(index);
    }
}

std::uint32_t GC::allocateObject(
    std::uint16_t classId
) {
    maybeCollect();

    ObjectInstance object;
    object.classId = classId;

    const auto& classInfo = vm.getClass(classId);

    object.fields.resize(
        classInfo.fields.size(),
        NullValue{}
    );

    std::uint32_t index;

    if (!freeObjectIndices.empty()) {
        index = freeObjectIndices.back();
        freeObjectIndices.pop_back();

        vm.objects[index] = std::move(object);
        objectAlive[index] = true;
        objectMarks[index] = false;
    } else {
        if (
            vm.objects.size() >=
            std::numeric_limits<std::uint32_t>::max()
        ) {
            throw std::runtime_error(
                "Object heap limit exceeded"
            );
        }

        index = static_cast<std::uint32_t>(
            vm.objects.size()
        );

        vm.objects.push_back(
            std::move(object)
        );

        objectAlive.push_back(true);
        objectMarks.push_back(false);
    }

    ++allocationsSinceGC;

    return index;
}

std::uint32_t GC::allocateArray(
    std::uint8_t elementType,
    std::size_t size
) {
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

    if (!freeArrayIndices.empty()) {
        index = freeArrayIndices.back();
        freeArrayIndices.pop_back();

        vm.arrays[index] = std::move(array);
        arrayAlive[index] = true;
        arrayMarks[index] = false;
    } else {
        if (
            vm.arrays.size() >=
            std::numeric_limits<std::uint32_t>::max()
        ) {
            throw std::runtime_error(
                "Array heap limit exceeded"
            );
        }

        index = static_cast<std::uint32_t>(
            vm.arrays.size()
        );

        vm.arrays.push_back(
            std::move(array)
        );

        arrayAlive.push_back(true);
        arrayMarks.push_back(false);
    }

    ++allocationsSinceGC;

    return index;
}

void GC::reset() {
    objectAlive.clear();
    arrayAlive.clear();

    objectMarks.clear();
    arrayMarks.clear();

    freeObjectIndices.clear();
    freeArrayIndices.clear();

    allocationsSinceGC = 0;
}