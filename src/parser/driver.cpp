#include "parser/driver.hpp"
#include "parser.hpp"
minic::Parser::symbol_type yylex(minic::ParseContext& ctx) {
    const auto& t = ctx.tokens.at(ctx.cursor++);
    ctx.last = t.value.pos;
    using K = minic::TokenKind;
    using P = minic::Parser;
    switch (t.kind) {
    case K::End: return P::make_YYEOF();
#define MAP(kind, token) case K::kind: return P::make_##token(t.value)
    MAP(Identifier, IDENT); MAP(Integer, INTEGER); MAP(Int, INT); MAP(Bool, BOOL);
    MAP(True, TRUE); MAP(False, FALSE); MAP(If, IF); MAP(Else, ELSE); MAP(While, WHILE);
    MAP(Return, RETURN); MAP(Plus, PLUS); MAP(Minus, MINUS); MAP(Star, STAR); MAP(Slash, SLASH);
    MAP(Less, LT); MAP(Greater, GT); MAP(LessEqual, LE); MAP(GreaterEqual, GE);
    MAP(Equal, EQ); MAP(NotEqual, NE); MAP(And, AND); MAP(Or, OR); MAP(Not, NOT);
    MAP(Assign, ASSIGN); MAP(LParen, LP); MAP(RParen, RP); MAP(LBrace, LB); MAP(RBrace, RB);
    MAP(Semi, SEMI); MAP(Comma, COMMA);
#undef MAP
    }
    throw std::logic_error("unmapped token");
}
namespace minic {
Program parse(const std::vector<Token>& tokens) {
    ParseContext ctx{tokens, 0, {}, {}};
    Parser parser(ctx);
    if (parser.parse() != 0) throw Diagnostic("parser", ctx.last, "parse failed");
    return std::move(ctx.program);
}
}
