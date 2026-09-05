#pragma once

#include "tokenkind.hpp"
#include <string>

struct Token {
    TokenKind kind;
    std::string text;

    int line;
    int column;
};