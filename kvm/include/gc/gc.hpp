#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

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
    void markObject(std::uint32_t index);
    void markArray(std::uint32_t index);

    void sweepObjects();
    void sweepArrays();

    VM& vm;

    std::vector<bool> objectAlive;
    std::vector<bool> arrayAlive;

    std::vector<bool> objectMarks;
    std::vector<bool> arrayMarks;

    std::vector<std::uint32_t> freeObjectIndices;
    std::vector<std::uint32_t> freeArrayIndices;

    std::size_t allocationsSinceGC = 0;
    std::size_t gcThreshold = 1024;
    bool stressMode = false;
};