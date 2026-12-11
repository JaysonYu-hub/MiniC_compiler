#include "parser/driver.hpp"
#include "parser.hpp"

// 与旧课程的 yylval + return TOKEN 接口相同，但 Token 从已经扫描好的列表中取。
// token_val 只是借用列表元素的地址；列表在整个 parse 调用期间保持不变。
int yylex(minic::Parser::semantic_type* yylval, minic::ParseContext& ctx) {
    const auto& token = ctx.tokens.at(ctx.cursor++);
    ctx.last = token.value.pos;
    yylval->token_val = &token.value;

    switch (token.kind) {
    case minic::TokenKind::End:
        return minic::Parser::token::YYEOF;
    case minic::TokenKind::Identifier:
        return minic::Parser::token::IDENT;
    case minic::TokenKind::Integer:
        return minic::Parser::token::INTEGER;
    case minic::TokenKind::Int:
        return minic::Parser::token::INT;
    case minic::TokenKind::Bool:
        return minic::Parser::token::BOOL;
    case minic::TokenKind::True:
        return minic::Parser::token::TRUE;
    case minic::TokenKind::False:
        return minic::Parser::token::FALSE;
    case minic::TokenKind::If:
        return minic::Parser::token::IF;
    case minic::TokenKind::Else:
        return minic::Parser::token::ELSE;
    case minic::TokenKind::While:
        return minic::Parser::token::WHILE;
    case minic::TokenKind::Return:
        return minic::Parser::token::RETURN;
    case minic::TokenKind::Plus:
        return minic::Parser::token::PLUS;
    case minic::TokenKind::Minus:
        return minic::Parser::token::MINUS;
    case minic::TokenKind::Star:
        return minic::Parser::token::STAR;
    case minic::TokenKind::Slash:
        return minic::Parser::token::SLASH;
    case minic::TokenKind::Less:
        return minic::Parser::token::LT;
    case minic::TokenKind::Greater:
        return minic::Parser::token::GT;
    case minic::TokenKind::LessEqual:
        return minic::Parser::token::LE;
    case minic::TokenKind::GreaterEqual:
        return minic::Parser::token::GE;
    case minic::TokenKind::Equal:
        return minic::Parser::token::EQ;
    case minic::TokenKind::NotEqual:
        return minic::Parser::token::NE;
    case minic::TokenKind::And:
        return minic::Parser::token::AND;
    case minic::TokenKind::Or:
        return minic::Parser::token::OR;
    case minic::TokenKind::Not:
        return minic::Parser::token::NOT;
    case minic::TokenKind::Assign:
        return minic::Parser::token::ASSIGN;
    case minic::TokenKind::LParen:
        return minic::Parser::token::LP;
    case minic::TokenKind::RParen:
        return minic::Parser::token::RP;
    case minic::TokenKind::LBrace:
        return minic::Parser::token::LB;
    case minic::TokenKind::RBrace:
        return minic::Parser::token::RB;
    case minic::TokenKind::Semi:
        return minic::Parser::token::SEMI;
    case minic::TokenKind::Comma:
        return minic::Parser::token::COMMA;
    }
    throw std::logic_error("unmapped token");
}

namespace minic {

Program parse(const std::vector<Token>& tokens) {
    ParseContext ctx{tokens, 0, {}, {}};
    Parser parser(ctx);

    if (parser.parse() != 0) {
        throw Diagnostic("parser", ctx.last, "parse failed");
    }
    return std::move(ctx.program);
}

} // namespace minic
