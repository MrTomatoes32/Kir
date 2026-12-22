#include "optimizer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <set>
#include <stdexcept>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

using RegisterSet =
    std::unordered_set<RegisterIndex>;

struct InstructionEffects {
    std::vector<RegisterIndex> uses;
    std::vector<RegisterIndex> definitions;
};

struct BasicBlock {
    std::size_t begin = 0;
    std::size_t end = 0;

    std::vector<std::size_t> successors;

    RegisterSet use;
    RegisterSet definitions;

    RegisterSet liveIn;
    RegisterSet liveOut;
};

struct ControlFlowGraph {
    std::vector<BasicBlock> blocks;
    std::vector<std::size_t> instructionToBlock;
};

struct RegisterComponent {
    std::vector<RegisterIndex> registers;

    RegisterIndex originalBase = 0;

    std::size_t width = 1;
};

struct AllocatedComponent {
    std::size_t componentIndex = 0;
    std::size_t base = 0;
    std::size_t width = 1;
};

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
        return false;
    }

    std::vector<RegisterIndex> group;
    group.reserve(count);

    for (std::size_t i = 0; i < count; ++i) {
        const RegisterIndex reg =
            static_cast<RegisterIndex>(
                static_cast<std::size_t>(first) + i
            );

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

bool collectInstructionEffects(
    const Bytecode& bytecode,
    const Instruction& instruction,
    RegisterIndex registerCount,
    InstructionEffects& effects,
    std::vector<std::vector<RegisterIndex>>& callGroups,
    std::vector<bool>& grouped
) {
    const auto use = [&](RegisterIndex reg) {
        if (reg >= registerCount) {
            return false;
        }

        effects.uses.push_back(reg);
        return true;
    };

    const auto define = [&](RegisterIndex reg) {
        if (reg >= registerCount) {
            return false;
        }

        effects.definitions.push_back(reg);
        return true;
    };

    const auto addArguments = [&](
        RegisterIndex first,
        std::size_t count
    ) {
        if (
            !addCallGroup(
                callGroups,
                grouped,
                first,
                count
            )
        ) {
            return false;
        }

        for (std::size_t i = 0; i < count; ++i) {
            if (
                !use(
                    static_cast<RegisterIndex>(
                        static_cast<std::size_t>(first) + i
                    )
                )
            ) {
                return false;
            }
        }

        return true;
    };

    switch (instruction.opcode) {
        case OpCode::NOP:
        case OpCode::JUMP:
        case OpCode::HALT:
            return true;

        case OpCode::LOAD_CONST:
        case OpCode::LOAD_GLOBAL:
        case OpCode::NEW_OBJECT:
            return define(instruction.dst);

        case OpCode::STORE_GLOBAL:
        case OpCode::JUMP_IF_FALSE:
        case OpCode::RETURN:
            return use(instruction.src1);

        case OpCode::MOVE:
            return
                define(instruction.dst) &&
                use(instruction.src1);

        case OpCode::CALL: {
            if (
                instruction.operand >=
                bytecode.functions.size()
            ) {
                return false;
            }

            const FunctionInfo& target =
                bytecode.functions[instruction.operand];

            const bool returnsValue =
                target.hasReturnType ||
                target.isAsync;

            return
                (
                    returnsValue
                        ? define(instruction.dst)
                        : use(instruction.dst)
                ) &&
                addArguments(
                    instruction.src1,
                    instruction.src2
                );
        }

        case OpCode::CALL_INDIRECT:
            return
                use(instruction.dst) &&
                use(instruction.src1) &&
                addArguments(
                    instruction.src2,
                    instruction.operand
                );

        case OpCode::AWAIT:
        case OpCode::IS:
        case OpCode::GET_FIELD:
        case OpCode::ARRAY_LENGTH:
        case OpCode::NEW_ARRAY:
        case OpCode::NOT:
        case OpCode::BIT_NOT:
        case OpCode::NEGATE:
            return
                define(instruction.dst) &&
                use(instruction.src1);

        case OpCode::SET_FIELD:
            return
                use(instruction.src1) &&
                use(instruction.src2);

        case OpCode::GET_INDEX:
        case OpCode::SET_INDEX:
            return
                (
                    instruction.opcode == OpCode::SET_INDEX
                        ? use(instruction.dst)
                        : define(instruction.dst)
                ) &&
                use(instruction.src1) &&
                use(instruction.src2);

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
            return
                define(instruction.dst) &&
                use(instruction.src1) &&
                use(instruction.src2);

        case OpCode::PUSH_HANDLER:
        case OpCode::POP_HANDLER:
        case OpCode::THROW:
            return false;
    }

    return false;
}

bool buildControlFlowGraph(
    const Bytecode& bytecode,
    std::size_t begin,
    std::size_t end,
    ControlFlowGraph& graph
) {
    if (begin >= end) {
        return false;
    }

    std::set<std::size_t> leaders;

    leaders.insert(begin);
    leaders.insert(end);

    for (std::size_t i = begin; i < end; ++i) {
        const Instruction& instruction =
            bytecode.instructions[i];

        if (
            instruction.opcode == OpCode::JUMP ||
            instruction.opcode == OpCode::JUMP_IF_FALSE
        ) {
            const std::size_t target =
                instruction.operand;

            if (
                target < begin ||
                target > end
            ) {
                return false;
            }

            leaders.insert(target);

            if (i + 1 < end) {
                leaders.insert(i + 1);
            }
        }
        else if (
            instruction.opcode == OpCode::RETURN ||
            instruction.opcode == OpCode::HALT
        ) {
            if (i + 1 < end) {
                leaders.insert(i + 1);
            }
        }
    }

    std::vector<std::size_t> boundaries(
        leaders.begin(),
        leaders.end()
    );

    graph.blocks.clear();

    graph.instructionToBlock.assign(
        end - begin,
        std::numeric_limits<std::size_t>::max()
    );

    for (
        std::size_t i = 0;
        i + 1 < boundaries.size();
        ++i
    ) {
        BasicBlock block;

        block.begin = boundaries[i];
        block.end = boundaries[i + 1];

        if (block.begin >= block.end) {
            continue;
        }

        const std::size_t blockIndex =
            graph.blocks.size();

        for (
            std::size_t instructionIndex = block.begin;
            instructionIndex < block.end;
            ++instructionIndex
        ) {
            graph.instructionToBlock[
                instructionIndex - begin
            ] = blockIndex;
        }

        graph.blocks.push_back(
            std::move(block)
        );
    }

    const auto addSuccessor = [&](
        BasicBlock& block,
        std::size_t target
    ) {
        if (target == end) {
            return true;
        }

        if (target < begin || target >= end) {
            return false;
        }

        const std::size_t index =
            graph.instructionToBlock[target - begin];

        if (
            index ==
            std::numeric_limits<std::size_t>::max()
        ) {
            return false;
        }

        if (
            std::find(
                block.successors.begin(),
                block.successors.end(),
                index
            ) == block.successors.end()
        ) {
            block.successors.push_back(index);
        }

        return true;
    };

    for (BasicBlock& block : graph.blocks) {
        const Instruction& last =
            bytecode.instructions[block.end - 1];

        switch (last.opcode) {
            case OpCode::JUMP:
                if (
                    !addSuccessor(
                        block,
                        last.operand
                    )
                ) {
                    return false;
                }
                break;

            case OpCode::JUMP_IF_FALSE:
                if (
                    !addSuccessor(
                        block,
                        last.operand
                    ) ||
                    !addSuccessor(
                        block,
                        block.end
                    )
                ) {
                    return false;
                }
                break;

            case OpCode::RETURN:
            case OpCode::HALT:
                break;

            default:
                if (
                    !addSuccessor(
                        block,
                        block.end
                    )
                ) {
                    return false;
                }
                break;
        }
    }

    return true;
}

bool buildInstructionEffects(
    const Bytecode& bytecode,
    std::size_t begin,
    std::size_t end,
    RegisterIndex registerCount,
    std::vector<InstructionEffects>& effects,
    std::vector<std::vector<RegisterIndex>>& callGroups,
    std::vector<bool>& grouped,
    std::vector<bool>& usedRegisters
) {
    effects.resize(end - begin);

    grouped.assign(
        registerCount,
        false
    );

    usedRegisters.assign(
        registerCount,
        false
    );

    for (std::size_t i = begin; i < end; ++i) {
        InstructionEffects& current =
            effects[i - begin];

        if (
            !collectInstructionEffects(
                bytecode,
                bytecode.instructions[i],
                registerCount,
                current,
                callGroups,
                grouped
            )
        ) {
            return false;
        }

        for (RegisterIndex reg : current.uses) {
            usedRegisters[reg] = true;
        }

        for (RegisterIndex reg : current.definitions) {
            usedRegisters[reg] = true;
        }
    }

    return true;
}

void buildBlockUseDef(
    ControlFlowGraph& graph,
    const std::vector<InstructionEffects>& effects,
    std::size_t begin
) {
    for (BasicBlock& block : graph.blocks) {
        block.use.clear();
        block.definitions.clear();

        for (
            std::size_t i = block.begin;
            i < block.end;
            ++i
        ) {
            const InstructionEffects& current =
                effects[i - begin];

            for (RegisterIndex reg : current.uses) {
                if (!block.definitions.contains(reg)) {
                    block.use.insert(reg);
                }
            }

            for (
                RegisterIndex reg :
                current.definitions
            ) {
                block.definitions.insert(reg);
            }
        }
    }
}

void calculateLiveness(
    ControlFlowGraph& graph
) {
    bool changed = true;

    while (changed) {
        changed = false;

        for (
            std::size_t reverseIndex = graph.blocks.size();
            reverseIndex > 0;
            --reverseIndex
        ) {
            BasicBlock& block =
                graph.blocks[reverseIndex - 1];

            RegisterSet newLiveOut;

            for (
                std::size_t successor :
                block.successors
            ) {
                const RegisterSet& successorLiveIn =
                    graph.blocks[successor].liveIn;

                newLiveOut.insert(
                    successorLiveIn.begin(),
                    successorLiveIn.end()
                );
            }

            RegisterSet newLiveIn =
                block.use;

            for (RegisterIndex reg : newLiveOut) {
                if (!block.definitions.contains(reg)) {
                    newLiveIn.insert(reg);
                }
            }

            if (
                newLiveOut != block.liveOut ||
                newLiveIn != block.liveIn
            ) {
                block.liveOut =
                    std::move(newLiveOut);

                block.liveIn =
                    std::move(newLiveIn);

                changed = true;
            }
        }
    }
}

void addInterference(
    std::vector<RegisterSet>& graph,
    RegisterIndex left,
    RegisterIndex right
) {
    if (left == right) {
        return;
    }

    graph[left].insert(right);
    graph[right].insert(left);
}

void buildInterferenceGraph(
    const ControlFlowGraph& cfg,
    const std::vector<InstructionEffects>& effects,
    std::size_t begin,
    std::vector<RegisterSet>& interference
) {
    for (const BasicBlock& block : cfg.blocks) {
        RegisterSet live =
            block.liveOut;

        for (
            std::size_t i = block.end;
            i > block.begin;
            --i
        ) {
            const InstructionEffects& current =
                effects[i - 1 - begin];

            for (
                RegisterIndex definition :
                current.definitions
            ) {
                for (RegisterIndex other : live) {
                    addInterference(
                        interference,
                        definition,
                        other
                    );
                }
            }

            for (
                RegisterIndex definition :
                current.definitions
            ) {
                live.erase(definition);
            }

            for (RegisterIndex use : current.uses) {
                live.insert(use);
            }
        }
    }
}

bool buildComponents(
    RegisterIndex parameterCount,
    const std::vector<bool>& usedRegisters,
    const std::vector<bool>& grouped,
    const std::vector<std::vector<RegisterIndex>>& callGroups,
    std::vector<RegisterComponent>& components
) {
    for (const auto& group : callGroups) {
        RegisterComponent component;

        component.registers = group;
        component.originalBase = group.front();
        component.width = group.size();

        for (RegisterIndex reg : group) {
            if (reg < parameterCount) {
                return false;
            }
        }

        components.push_back(
            std::move(component)
        );
    }

    for (
        std::size_t i = parameterCount;
        i < usedRegisters.size();
        ++i
    ) {
        if (
            grouped[i] ||
            !usedRegisters[i]
        ) {
            continue;
        }

        RegisterComponent component;

        component.registers.push_back(
            static_cast<RegisterIndex>(i)
        );

        component.originalBase =
            static_cast<RegisterIndex>(i);

        component.width = 1;

        components.push_back(
            std::move(component)
        );
    }

    return true;
}

void buildComponentInterference(
    const std::vector<RegisterComponent>& components,
    const std::vector<RegisterSet>& registerInterference,
    std::vector<RegisterSet>& componentInterference
) {
    std::vector<std::size_t> componentOfRegister(
        registerInterference.size(),
        std::numeric_limits<std::size_t>::max()
    );

    for (
        std::size_t i = 0;
        i < components.size();
        ++i
    ) {
        for (
            RegisterIndex reg :
            components[i].registers
        ) {
            componentOfRegister[reg] = i;
        }
    }

    componentInterference.resize(
        components.size()
    );

    for (
        std::size_t i = 0;
        i < components.size();
        ++i
    ) {
        for (
            RegisterIndex reg :
            components[i].registers
        ) {
            for (
                RegisterIndex other :
                registerInterference[reg]
            ) {
                const std::size_t otherComponent =
                    componentOfRegister[other];

                if (
                    otherComponent !=
                        std::numeric_limits<std::size_t>::max() &&
                    otherComponent != i
                ) {
                    componentInterference[i].insert(
                        otherComponent
                    );
                }
            }
        }
    }
}

bool allocateRegisters(
    const FunctionInfo& function,
    const std::vector<RegisterComponent>& components,
    const std::vector<RegisterSet>& componentInterference,
    std::vector<RegisterIndex>& mapping,
    RegisterIndex& newRegisterCount
) {
    mapping.assign(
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

    std::vector<std::size_t> order(
        components.size()
    );

    for (
        std::size_t i = 0;
        i < order.size();
        ++i
    ) {
        order[i] = i;
    }

    std::sort(
        order.begin(),
        order.end(),
        [&](std::size_t left, std::size_t right) {
            const std::size_t leftDegree =
                componentInterference[left].size();

            const std::size_t rightDegree =
                componentInterference[right].size();

            if (leftDegree != rightDegree) {
                return leftDegree > rightDegree;
            }

            if (
                components[left].width !=
                components[right].width
            ) {
                return
                    components[left].width >
                    components[right].width;
            }

            return
                components[left].originalBase <
                components[right].originalBase;
        }
    );

    std::vector<AllocatedComponent> allocated;

    std::size_t highestRegister =
        std::max<std::size_t>(
            function.parameterCount,
            1
        );

    for (std::size_t componentIndex : order) {
        const RegisterComponent& component =
            components[componentIndex];

        std::size_t candidate =
            function.parameterCount;

        while (true) {
            bool conflict = false;
            std::size_t nextCandidate = candidate;

            for (const AllocatedComponent& active : allocated) {
                if (
                    !componentInterference[componentIndex].contains(
                        active.componentIndex
                    )
                ) {
                    continue;
                }

                const bool overlaps =
                    candidate < active.base + active.width &&
                    active.base < candidate + component.width;

                if (!overlaps) {
                    continue;
                }

                conflict = true;

                nextCandidate = std::max(
                    nextCandidate,
                    active.base + active.width
                );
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

        for (
            std::size_t i = 0;
            i < component.registers.size();
            ++i
        ) {
            mapping[component.registers[i]] =
                static_cast<RegisterIndex>(
                    candidate + i
                );
        }

        allocated.push_back({
            componentIndex,
            candidate,
            component.width
        });

        highestRegister = std::max(
            highestRegister,
            candidate + component.width
        );
    }

    if (
        highestRegister >
        std::numeric_limits<RegisterIndex>::max()
    ) {
        return false;
    }

    newRegisterCount =
        static_cast<RegisterIndex>(
            highestRegister
        );

    return true;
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
        case OpCode::HALT:
            return;

        case OpCode::LOAD_CONST:
        case OpCode::LOAD_GLOBAL:
        case OpCode::NEW_OBJECT:
            instruction.dst = mapped(instruction.dst);
            return;

        case OpCode::MOVE:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            return;

        case OpCode::STORE_GLOBAL:
        case OpCode::JUMP_IF_FALSE:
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
        case OpCode::IS:
        case OpCode::GET_FIELD:
        case OpCode::ARRAY_LENGTH:
        case OpCode::NEW_ARRAY:
        case OpCode::NOT:
        case OpCode::BIT_NOT:
        case OpCode::NEGATE:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            return;

        case OpCode::SET_FIELD:
            instruction.src1 = mapped(instruction.src1);
            instruction.src2 = mapped(instruction.src2);
            return;

        case OpCode::GET_INDEX:
        case OpCode::SET_INDEX:
            instruction.dst = mapped(instruction.dst);
            instruction.src1 = mapped(instruction.src1);
            instruction.src2 = mapped(instruction.src2);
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

        case OpCode::PUSH_HANDLER:
        case OpCode::POP_HANDLER:
        case OpCode::THROW:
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

    std::vector<std::vector<RegisterIndex>> callGroups;

    std::vector<InstructionEffects> effects;

    std::vector<bool> grouped;
    std::vector<bool> usedRegisters;

    if (
        !buildInstructionEffects(
            bytecode,
            begin,
            end,
            function.registerCount,
            effects,
            callGroups,
            grouped,
            usedRegisters
        )
    ) {
        return false;
    }

    ControlFlowGraph cfg;

    if (
        !buildControlFlowGraph(
            bytecode,
            begin,
            end,
            cfg
        )
    ) {
        return false;
    }

    buildBlockUseDef(
        cfg,
        effects,
        begin
    );

    calculateLiveness(cfg);

    std::vector<RegisterSet> interference(
        function.registerCount
    );

    buildInterferenceGraph(
        cfg,
        effects,
        begin,
        interference
    );

    std::vector<RegisterComponent> components;

    if (
        !buildComponents(
            function.parameterCount,
            usedRegisters,
            grouped,
            callGroups,
            components
        )
    ) {
        return false;
    }

    std::vector<RegisterSet> componentInterference;

    buildComponentInterference(
        components,
        interference,
        componentInterference
    );

    std::vector<RegisterIndex> mapping;

    RegisterIndex newRegisterCount = 0;

    if (
        !allocateRegisters(
            function,
            components,
            componentInterference,
            mapping,
            newRegisterCount
        )
    ) {
        return false;
    }

    for (std::size_t i = begin; i < end; ++i) {
        rewriteInstructionRegisters(
            bytecode.instructions[i],
            mapping
        );
    }

    function.registerCount =
        newRegisterCount;

    return true;
}

}

void optimizeBytecode(
    Bytecode& bytecode
) {
    std::vector<std::uint16_t> starts;

    starts.reserve(
        bytecode.functions.size()
    );

    for (const FunctionInfo& function : bytecode.functions) {
        if (function.registerCount != 0) {
            starts.push_back(
                function.address
            );
        }
    }

    std::sort(
        starts.begin(),
        starts.end()
    );

    starts.erase(
        std::unique(
            starts.begin(),
            starts.end()
        ),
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

        const std::size_t begin =
            function.address;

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