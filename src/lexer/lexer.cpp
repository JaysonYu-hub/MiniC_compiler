#include "lexer/token.hpp"
#include <limits>
struct yy_buffer_state;
using YY_BUFFER_STATE = yy_buffer_state*;
YY_BUFFER_STATE yy_scan_bytes(const char*, int);
void yy_delete_buffer(YY_BUFFER_STATE);
int yylex();
int yylex_destroy();
namespace minic {
ScannerState* scannerState = nullptr;
void ScannerState::advance(const char* text, int length) {
    start = next;
    for (int i = 0; i < length; ++i) {
        if (text[i] == '\n') { ++next.line; next.column = 1; }
        else ++next.column;
    }
}
void ScannerState::emit(TokenKind kind, const char* text, int length) {
    tokens.push_back({kind, {std::string(text, length), start}});
}
std::vector<Token> lex(const std::string& source) {
    if (source.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
        throw Diagnostic("lexer", {}, "source file too large");
    ScannerState state;
    scannerState = &state;
    auto buffer = yy_scan_bytes(source.data(), static_cast<int>(source.size()));
    try { yylex(); }
    catch (...) {
        yy_delete_buffer(buffer); yylex_destroy(); scannerState = nullptr; throw;
    }
    yy_delete_buffer(buffer); yylex_destroy(); scannerState = nullptr;
    state.tokens.push_back({TokenKind::End, {"", state.next}});
    return state.tokens;
}
void printTokens(const std::vector<Token>& tokens, std::ostream& out) {
    static const char* names[] = {"EOF", "IDENT", "INTEGER", "INT", "BOOL", "TRUE", "FALSE",
        "IF", "ELSE", "WHILE", "RETURN", "PLUS", "MINUS", "STAR", "SLASH", "LT", "GT",
        "LE", "GE", "EQ", "NE", "AND", "OR", "NOT", "ASSIGN", "LPAREN", "RPAREN",
        "LBRACE", "RBRACE", "SEMI", "COMMA"};
    for (const auto& t : tokens)
        out << t.value.pos.line << ':' << t.value.pos.column << ' '
            << names[static_cast<int>(t.kind)] << " '" << t.value.text << "'\n";
}
}
