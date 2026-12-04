#pragma once

#include <cstdint>

enum class OpCode : std::uint8_t {
    NOP        = 0x00,

    LOAD_CONST = 0x01,
    MOVE       = 0x02,

    LOAD_GLOBAL  = 0x03,
    STORE_GLOBAL = 0x04,

    ADD        = 0x10,
    SUB        = 0x11,
    MUL        = 0x12,
    DIV        = 0x13,
    MOD        = 0x14,

    EQ         = 0x15,
    NE         = 0x16,
    LT         = 0x17,
    GT         = 0x18,
    LE         = 0x19,
    GE         = 0x1A,
    NOT        = 0x1B,

    AND        = 0x1C,
    OR         = 0x1D,
    IS         = 0x1E,

    JUMP       = 0x21,
    JUMP_IF_FALSE = 0x22,

    CALL       = 0x23,

    HALT       = 0x24,

    NEW_OBJECT = 0x25,
    GET_FIELD  = 0x26,
    SET_FIELD  = 0x27,

    NEW_ARRAY  = 0x28,
    GET_INDEX  = 0x29,
    SET_INDEX  = 0x2A,
    ARRAY_LENGTH = 0x2B,

    RETURN     = 0x30,

    BIT_AND    = 0x31,
    BIT_OR     = 0x32,
    BIT_XOR    = 0x33,
    BIT_NOT    = 0x34,
    SHIFT_LEFT = 0x35,
    SHIFT_RIGHT = 0x36,
    NEGATE     = 0x37,

    PUSH_HANDLER = 0x40,
    POP_HANDLER  = 0x41,
    THROW        = 0x42,
    
    CALL_INDIRECT = 0x43,
    AWAIT        = 0x44
};

enum class IsTargetKind : std::uint8_t {
    Class = 1,
    ValueType = 2
};