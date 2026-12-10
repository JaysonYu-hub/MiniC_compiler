#pragma once
#include "common/source.hpp"
#include <vector>
#include <ostream>
namespace minic {
enum class TokenKind {
    End, Identifier, Integer, Int, Bool, True, False, If, Else, While, Return,
    Plus, Minus, Star, Slash, Less, Greater, LessEqual, GreaterEqual, Equal,
    NotEqual, And, Or, Not, Assign, LParen, RParen, LBrace, RBrace, Semi, Comma
};
struct Lexeme { std::string text; Position pos; };
struct Token { TokenKind kind; Lexeme value; };
std::vector<Token> lex(const std::string& source);
void printTokens(const std::vector<Token>& tokens, std::ostream& out);
// Flex 每次匹配都推进位置，包括空白和注释；输出 Token 使用匹配开始位置。
struct ScannerState {
    std::vector<Token> tokens;
    Position next, start, comment;
    void advance(const char* text, int length);
    void emit(TokenKind kind, const char* text, int length);
};
extern ScannerState* scannerState;
}
