#pragma once

#include <string>
#include <vector>

#include "token.hpp"

class Lexer {
public:
    explicit Lexer(const std::string& source);

    std::vector<Token> tokenize();

private:
    std::string source;
    std::size_t position = 0;
    int line = 1;
    int column = 1;
};