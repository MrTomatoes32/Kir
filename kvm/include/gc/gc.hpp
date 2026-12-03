#pragma once

#include <cstddef>
#include <cstdint>

class VM;

class GC {
public:
    explicit GC(VM& vm);

    void collect();
    void maybeCollect();

    void setThreshold(std::size_t threshold);
    void setStressMode(bool enabled);

    std::uint32_t allocateObject(
        std::uint16_t classId
    );

    std::uint32_t allocateArray(
        std::uint8_t elementType,
        std::size_t size
    );

    void reset();

private:
    void markRoots();

    void markObject(
        std::uint32_t index
    );

    void markArray(
        std::uint32_t index
    );

    void sweepObjects();
    void sweepArrays();

    VM& vm;

    bool stressMode = false;
};