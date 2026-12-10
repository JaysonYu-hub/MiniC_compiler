#pragma once
#include "ast/ast.hpp"
#include "lexer/token.hpp"
namespace minic {
struct ParseContext {
    const std::vector<Token>& tokens;
    size_t cursor = 0;
    Position last;
    Program program;
};
Program parse(const std::vector<Token>& tokens);
}
