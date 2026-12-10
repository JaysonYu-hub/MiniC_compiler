%option noyywrap nounput noinput nodefault
%x COMMENT
%{
#include "lexer/token.hpp"
using namespace minic;
#define YY_USER_ACTION scannerState->advance(yytext, yyleng);
#define EMIT(kind) scannerState->emit(TokenKind::kind, yytext, yyleng)
%}
%%
[ \t\r\n]+             { }
"//"[^\r\n]*           { }
"/*"                    { scannerState->comment = scannerState->start; BEGIN(COMMENT); }
<COMMENT>"*/"           { BEGIN(INITIAL); }
<COMMENT>[^*\n]+        { }
<COMMENT>"*"            { }
<COMMENT>\n             { }
<COMMENT><<EOF>>        { BEGIN(INITIAL); throw Diagnostic("lexer", scannerState->comment, "unterminated block comment"); }
"int"                   { EMIT(Int); }
"bool"                  { EMIT(Bool); }
"true"                  { EMIT(True); }
"false"                 { EMIT(False); }
"if"                    { EMIT(If); }
"else"                  { EMIT(Else); }
"while"                 { EMIT(While); }
"return"                { EMIT(Return); }
[0-9]+[a-zA-Z_][a-zA-Z_0-9]* { throw Diagnostic("lexer", scannerState->start, "invalid integer literal"); }
[0-9]+                  { EMIT(Integer); }
[a-zA-Z_][a-zA-Z_0-9]*  { EMIT(Identifier); }
"<="                    { EMIT(LessEqual); }
">="                    { EMIT(GreaterEqual); }
"=="                    { EMIT(Equal); }
"!="                    { EMIT(NotEqual); }
"&&"                    { EMIT(And); }
"||"                    { EMIT(Or); }
"+"                     { EMIT(Plus); }
"-"                     { EMIT(Minus); }
"*"                     { EMIT(Star); }
"/"                     { EMIT(Slash); }
"<"                     { EMIT(Less); }
">"                     { EMIT(Greater); }
"!"                     { EMIT(Not); }
"="                     { EMIT(Assign); }
"("                     { EMIT(LParen); }
")"                     { EMIT(RParen); }
"{"                     { EMIT(LBrace); }
"}"                     { EMIT(RBrace); }
";"                     { EMIT(Semi); }
","                     { EMIT(Comma); }
.                       { throw Diagnostic("lexer", scannerState->start, std::string("illegal character: ") + yytext); }
%%
