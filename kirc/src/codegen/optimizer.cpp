#include "optimizer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

struct UnsupportedOptimization {};

struct RegisterInterval {
    std::size_t first = std::numeric_limits<std::size_t>::max();
    std::size_t last = 0;
    bool used = false;
};

struct RegisterComponent {
    std::vector<RegisterIndex> registers;
    std::size_t first = 0;
    std::size_t last = 0;
    RegisterIndex oldBase = 0;
    std::size_t width = 1;
};

struct AllocatedComponent {
    std::size_t last = 0;
    std::size_t base = 0;
    std::size_t width = 1;
};

void markRegister(
    std::vector<RegisterInterval>& intervals,
    RegisterIndex reg,
    std::size_t instructionIndex
) {
    if (reg >= intervals.size()) {
        throw std::runtime_error(
            "Bytecode optimizer found an out-of-range register"
        );
    }

    RegisterInterval& interval = intervals[reg];
    interval.first = std::min(
        interval.first,
        instructionIndex
    );
    interval.last = std::max(
        interval.last,
        instructionIndex
    );
    interval.used = true;
}

bool addCallGroup(
    std::vector<std::vector<RegisterIndex>>& groups,
    std::vector<bool>& grouped,
    RegisterIndex first,
    std::size_t count
) {
    if (count == 0) {
        return true;
    }

    if (
        static_cast<std::size_t>(first) + count >
        grouped.size()
    ) {
        throw std::runtime_error(
            "Bytecode optimizer found an invalid call argument range"
        );
    }

    std::vector<RegisterIndex> group;
    group.reserve(count);

    for (std::size_t i = 0; i < count; ++i) {
        const RegisterIndex reg =
            static_cast<RegisterIndex>(first + i);

        if (grouped[reg]) {
            return false;
        }

        grouped[reg] = true;
        group.push_back(reg);
    }

    groups.push_back(
        std::move(group)
    );

    return true;
}

void collectInstructionRegisters(
    const Instruction& instruction,
    std::size_t instructionIndex,
    std::vector<RegisterInterval>& intervals,
    std::vector<std::vector<RegisterIndex>>& callGroups,
    std::vector<bool>& grouped
) {
    const auto mark = [&](RegisterIndex reg) {
        markRegister(
            intervals,
            reg,
            instructionIndex
        );
    };

    switch (instruction.opcode) {
        case OpCode::NOP:
        case OpCode::JUMP:
        case OpCode::POP_HANDLER:
        case OpCode::HALT:
            return;

        case OpCode::LOAD_CONST:
        case OpCode::LOAD_GLOBAL:
        case OpCode::NEW_OBJECT:
            mark(instruction.dst);
            return;

        case OpCode::MOVE:
            mark(instruction.dst);
            mark(instruction.src1);
            return;

        case OpCode::STORE_GLOBAL:
        case OpCode::JUMP_IF_FALSE:
        case OpCode::THROW:
        case OpCode::RETURN:
            mark(instruction.src1);
            return;

        case OpCode::CALL:
            mark(instruction.dst);
            if (instruction.src2 != 0) {
                if (!addCallGroup(
                    callGroups,
                    grouped,
                    instruction.src1,
                    instruction.src2
                )) {
                    throw UnsupportedOptimization{};
                }

                for (
                    std::size_t i = 0;
                    i < instruction.src2;
                    ++i
                ) {
                    mark(
                        static_cast<RegisterIndex>(
                            instruction.src1 + i
                        )
                    );
                }
            }
            return;

        case OpCode::CALL_INDIRECT:
            mark(instruction.dst);
            mark(instruction.src1);
            if (instruction.operand != 0) {
                if (!addCallGroup(
                    callGroups,
                    grouped,
                    instruction.src2,
                    instruction.operand
                )) {
                    throw UnsupportedOptimization{};
                }

                for (
                    std::size_t i = 0;
                    i < instruction.operand;
                    ++i
                ) {
                    mark(
                        static_cast<RegisterIndex>(
                            instruction.src2 + i
                        )
                    );
                }
            }
            return;

        case OpCode::PUSH_HANDLER:
            mark(instruction.dst);
            return;

        case OpCode::AWAIT:
            mark(instruction.dst);
            mark(instruction.src1);
            return;

        case OpCode::IS:
            mark(instruction.dst);
            mark(instruction.src1);
            return;

        case OpCode::GET_FIELD:
        case OpCode::ARRAY_LENGTH:
            mark(instruction.dst);
            mark(instruction.src1);
            return;

        case OpCode::SET_FIELD:
            mark(instruction.src1);
            mark(instruction.src2);
            return;

        case OpCode::NEW_ARRAY:
            mark(instruction.dst);
            mark(instruction.src1);
            return;

        case OpCode::GET_INDEX:
            mark(instruction.dst);
            mark(instruction.src1);
            mark(instruction.src2);
            return;

        case OpCode::SET_INDEX:
            mark(instruction.dst);
            mark(instruction.src1);
            mark(instruction.src2);
            return;

        case OpCode::NOT:
        case OpCode::BIT_NOT:
        case OpCode::NEGATE:
            mark(instruction.dst);
            mark(instruction.src1);
            return;

        case OpCode::ADD:
        case OpCode::SUB:
        case OpCode::MUL:
        case OpCode::DIV:
        case OpCode::MOD:
        case OpCode::EQ:
        case OpCode::NE:
        case OpCode::LT:
        case OpCode::GT:
        case OpCode::LE:
        case OpCode::GE:
        case OpCode::AND:
        case OpCode::OR:
        case OpCode::BIT_AND:
        case OpCode::BIT_OR:
        case OpCode::BIT_XOR:
        case OpCode::SHIFT_LEFT:
        case OpCode::SHIFT_RIGHT:
            mark(instruction.dst);
            mark(instruction.src1);
            mark(instruction.src2);
            return;
    }
}

void rewriteInstructionRegisters(
    Instruction& instruction,
    const std::vector<RegisterIndex>& mapping
) {
    const auto mapped = [&](RegisterIndex reg) {
        if (reg >= mapping.size()) {
            throw std::runtime_error(
                "Bytecode optimizer cannot remap an invalid register"
            );
        }

        return mapping[reg];
    };

    switch (instruction.opcode) {
        case OpCode::NOP:
        case OpCode::JUMP:
        case OpCode::POP_HANDLER:
        case OpCode::HALT:
            return;

        case OpCode::LOAD_CONST:
        case OpCode::LOAD_GLOBAL:
        case OpCode::NEW_OBJECT:
        case OpCode::PUSH_HANDLER:
            instruction.dst = mapped(instruction.dst);
            return;

        case OpCode::MOVE:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            return;

        case OpCode::STORE_GLOBAL:
        case OpCode::JUMP_IF_FALSE:
        case OpCode::THROW:
        case OpCode::RETURN:
            instruction.src1 = mapped(instruction.src1);
            return;

        case OpCode::CALL:
            instruction.dst = mapped(instruction.dst);
            if (instruction.src2 != 0) {
                instruction.src1 = mapped(instruction.src1);
            }
            return;

        case OpCode::CALL_INDIRECT:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            if (instruction.operand != 0) {
                instruction.src2 = mapped(instruction.src2);
            }
            return;

        case OpCode::AWAIT:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            return;

        case OpCode::IS:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            return;

        case OpCode::GET_FIELD:
        case OpCode::ARRAY_LENGTH:
        case OpCode::NEW_ARRAY:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            return;

        case OpCode::SET_FIELD:
            instruction.src1 = mapped(instruction.src1);
            instruction.src2 = mapped(instruction.src2);
            return;

        case OpCode::GET_INDEX:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            instruction.src2 = mapped(instruction.src2);
            return;

        case OpCode::SET_INDEX:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            instruction.src2 = mapped(instruction.src2);
            return;

        case OpCode::NOT:
        case OpCode::BIT_NOT:
        case OpCode::NEGATE:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            return;

        case OpCode::ADD:
        case OpCode::SUB:
        case OpCode::MUL:
        case OpCode::DIV:
        case OpCode::MOD:
        case OpCode::EQ:
        case OpCode::NE:
        case OpCode::LT:
        case OpCode::GT:
        case OpCode::LE:
        case OpCode::GE:
        case OpCode::AND:
        case OpCode::OR:
        case OpCode::BIT_AND:
        case OpCode::BIT_OR:
        case OpCode::BIT_XOR:
        case OpCode::SHIFT_LEFT:
        case OpCode::SHIFT_RIGHT:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            instruction.src2 = mapped(instruction.src2);
            return;
    }
}

bool optimizeFunction(
    Bytecode& bytecode,
    FunctionInfo& function,
    std::size_t begin,
    std::size_t end
) {
    if (
        function.registerCount == 0 ||
        function.parameterCount > function.registerCount ||
        begin >= end ||
        end > bytecode.instructions.size()
    ) {
        return false;
    }

    // Linear live intervals are not sufficient for loop-carried values: a
    // register read before a back-edge may remain live after the branch.
    // Leave functions containing backward branches untouched until the
    // optimizer has CFG-based liveness information.
    for (std::size_t i = begin; i < end; ++i) {
        const Instruction& instruction = bytecode.instructions[i];
        if (
            (instruction.opcode == OpCode::JUMP ||
             instruction.opcode == OpCode::JUMP_IF_FALSE) &&
            instruction.operand <= i
        ) {
            return false;
        }
    }

    std::vector<RegisterInterval> intervals(
        function.registerCount
    );

    // Call arguments occupy a contiguous register window in the bytecode.
    // Keep each window together while allocating the remaining live ranges.
    std::vector<std::vector<RegisterIndex>> callGroups;
    std::vector<bool> grouped(
        function.registerCount,
        false
    );

    try {
        for (std::size_t i = begin; i < end; ++i) {
            collectInstructionRegisters(
                bytecode.instructions[i],
                i - begin,
                intervals,
                callGroups,
                grouped
            );
        }
    } catch (const UnsupportedOptimization&) {
        return false;
    }

    for (const auto& group : callGroups) {
        for (RegisterIndex reg : group) {
            if (reg < function.parameterCount) {
                return false;
            }
        }
    }

    std::vector<RegisterComponent> components;
    components.reserve(function.registerCount);

    for (const auto& group : callGroups) {
        RegisterComponent component;
        component.registers = group;
        component.oldBase = group.front();
        component.width = group.size();
        component.first = std::numeric_limits<std::size_t>::max();
        component.last = 0;

        for (RegisterIndex reg : group) {
            if (!intervals[reg].used) {
                return false;
            }

            component.first = std::min(
                component.first,
                intervals[reg].first
            );
            component.last = std::max(
                component.last,
                intervals[reg].last
            );
        }

        components.push_back(
            std::move(component)
        );
    }

    for (
        std::size_t i = function.parameterCount;
        i < intervals.size();
        ++i
    ) {
        if (grouped[i] || !intervals[i].used) {
            continue;
        }

        RegisterComponent component;
        component.registers.push_back(
            static_cast<RegisterIndex>(i)
        );
        component.oldBase = static_cast<RegisterIndex>(i);
        component.first = intervals[i].first;
        component.last = intervals[i].last;
        component.width = 1;

        components.push_back(
            std::move(component)
        );
    }

    // Linear intervals conservatively cover branches, loops, and handlers.
    std::sort(
        components.begin(),
        components.end(),
        [](const RegisterComponent& left, const RegisterComponent& right) {
            if (left.first != right.first) {
                return left.first < right.first;
            }

            return left.width > right.width;
        }
    );

    std::vector<RegisterIndex> mapping(
        function.registerCount,
        0
    );

    for (
        RegisterIndex i = 0;
        i < function.parameterCount;
        ++i
    ) {
        mapping[i] = i;
    }

    std::vector<AllocatedComponent> allocated;
    std::size_t highestRegister = std::max<std::size_t>(
        function.parameterCount,
        1
    );

    for (const RegisterComponent& component : components) {
        std::size_t candidate = function.parameterCount;

        while (true) {
            bool conflict = false;
            std::size_t nextCandidate = candidate;

            for (const AllocatedComponent& active : allocated) {
                if (active.last < component.first) {
                    continue;
                }

                const bool overlaps =
                    candidate < active.base + active.width &&
                    active.base < candidate + component.width;

                if (overlaps) {
                    conflict = true;
                    nextCandidate = std::max(
                        nextCandidate,
                        active.base + active.width
                    );
                }
            }

            if (!conflict) {
                break;
            }

            candidate = nextCandidate;

            if (
                candidate + component.width >
                std::numeric_limits<RegisterIndex>::max()
            ) {
                return false;
            }
        }

        if (
            candidate + component.width >
            std::numeric_limits<RegisterIndex>::max()
        ) {
            return false;
        }

        for (std::size_t i = 0; i < component.registers.size(); ++i) {
            const RegisterIndex oldRegister =
                component.registers[i];

            mapping[oldRegister] =
                static_cast<RegisterIndex>(candidate + i);
        }

        allocated.push_back({
            component.last,
            candidate,
            component.width
        });

        highestRegister = std::max(
            highestRegister,
            candidate + component.width
        );
    }

    if (highestRegister > std::numeric_limits<RegisterIndex>::max()) {
        return false;
    }

    for (std::size_t i = begin; i < end; ++i) {
        rewriteInstructionRegisters(
            bytecode.instructions[i],
            mapping
        );
    }

    function.registerCount =
        static_cast<RegisterIndex>(highestRegister);

    return true;
}

}

void optimizeBytecode(Bytecode& bytecode) {
    std::vector<std::uint16_t> starts;
    starts.reserve(bytecode.functions.size());

    for (const FunctionInfo& function : bytecode.functions) {
        if (function.registerCount != 0) {
            starts.push_back(function.address);
        }
    }

    std::sort(starts.begin(), starts.end());
    starts.erase(
        std::unique(starts.begin(), starts.end()),
        starts.end()
    );

    for (FunctionInfo& function : bytecode.functions) {
        if (function.registerCount == 0) {
            continue;
        }

        const auto next = std::upper_bound(
            starts.begin(),
            starts.end(),
            function.address
        );

        const std::size_t begin = function.address;
        const std::size_t end =
            next == starts.end()
                ? bytecode.instructions.size()
                : *next;

        optimizeFunction(
            bytecode,
            function,
            begin,
            end
        );
    }
}
