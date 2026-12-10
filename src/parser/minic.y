%skeleton "lalr1.cc"
%require "3.0"
%define api.namespace {minic}
%define api.parser.class {Parser}
%define api.value.type variant
%define api.token.constructor
%define parse.error verbose
%parse-param { minic::ParseContext& ctx }
%lex-param { minic::ParseContext& ctx }
%code requires {
  #include "parser/driver.hpp"
}
%code provides {
  minic::Parser::symbol_type yylex(minic::ParseContext& ctx);
}
%token <minic::Lexeme> IDENT INTEGER INT BOOL TRUE FALSE IF ELSE WHILE RETURN
%token <minic::Lexeme> PLUS MINUS STAR SLASH LT GT LE GE EQ NE AND OR NOT ASSIGN
%token <minic::Lexeme> LP RP LB RB SEMI COMMA
%precedence IF_WITHOUT_ELSE
%precedence ELSE
%type <minic::Type> type
%type <minic::StmtPtr> block item statement declaration
%type <std::vector<minic::StmtPtr>> items nonempty_items
%type <minic::Binding> binding
%type <std::vector<minic::Binding>> bindings
%type <minic::ExprPtr> expression logical_or logical_and equality relation additive multiplicative unary primary
%%
program:
  nonempty_items { ctx.program.root = std::make_unique<minic::Stmt>(minic::Stmt::Kind::Block, minic::Position{}); ctx.program.root->items = std::move($1); }
| %empty { ctx.program.root = std::make_unique<minic::Stmt>(minic::Stmt::Kind::Block, minic::Position{}); }
| type IDENT LP RP block {
    if ($1 != minic::Type::Int || $2.text != "main") throw minic::Diagnostic("parser", $2.pos, "only int main() is supported");
    ctx.program.hasMain = true; ctx.program.root = std::move($5);
  }
;
items: %empty { $$ = std::vector<minic::StmtPtr>{}; }
| items item { $1.push_back(std::move($2)); $$ = std::move($1); };
nonempty_items: item { $$ = std::vector<minic::StmtPtr>{}; $$.push_back(std::move($1)); }
| nonempty_items item { $1.push_back(std::move($2)); $$ = std::move($1); };
item: declaration { $$ = std::move($1); } | statement { $$ = std::move($1); };
block: LB items RB { $$ = std::make_unique<minic::Stmt>(minic::Stmt::Kind::Block, $1.pos); $$->items = std::move($2); };
type: INT { $$ = minic::Type::Int; } | BOOL { $$ = minic::Type::Bool; };
declaration: type bindings SEMI {
  $$ = std::make_unique<minic::Stmt>(minic::Stmt::Kind::Decl, $2.front().pos);
  $$->declaredType = $1; $$->bindings = std::move($2);
};
bindings: binding { $$ = std::vector<minic::Binding>{}; $$.push_back(std::move($1)); }
| bindings COMMA binding { $1.push_back(std::move($3)); $$ = std::move($1); };
binding: IDENT { $$ = minic::Binding{$1.text, $1.pos, nullptr, -1}; }
| IDENT ASSIGN expression { $$ = minic::Binding{$1.text, $1.pos, std::move($3), -1}; };
statement:
  block { $$ = std::move($1); }
| SEMI { $$ = std::make_unique<minic::Stmt>(minic::Stmt::Kind::Empty, $1.pos); }
| IDENT ASSIGN expression SEMI { $$ = std::make_unique<minic::Stmt>(minic::Stmt::Kind::Assign, $1.pos); $$->name = $1.text; $$->expression = std::move($3); }
| IF LP expression RP statement %prec IF_WITHOUT_ELSE { $$ = std::make_unique<minic::Stmt>(minic::Stmt::Kind::If, $1.pos); $$->expression = std::move($3); $$->body = std::move($5); }
| IF LP expression RP statement ELSE statement { $$ = std::make_unique<minic::Stmt>(minic::Stmt::Kind::If, $1.pos); $$->expression = std::move($3); $$->body = std::move($5); $$->alternative = std::move($7); }
| WHILE LP expression RP statement { $$ = std::make_unique<minic::Stmt>(minic::Stmt::Kind::While, $1.pos); $$->expression = std::move($3); $$->body = std::move($5); }
| RETURN expression SEMI { $$ = std::make_unique<minic::Stmt>(minic::Stmt::Kind::Return, $1.pos); $$->expression = std::move($2); }
;
expression: logical_or { $$ = std::move($1); };
logical_or: logical_and { $$ = std::move($1); }
| logical_or OR logical_and { $$ = minic::binary($2.pos, minic::Op::Or, std::move($1), std::move($3)); };
logical_and: equality { $$ = std::move($1); }
| logical_and AND equality { $$ = minic::binary($2.pos, minic::Op::And, std::move($1), std::move($3)); };
equality: relation { $$ = std::move($1); }
| equality EQ relation { $$ = minic::binary($2.pos, minic::Op::Equal, std::move($1), std::move($3)); }
| equality NE relation { $$ = minic::binary($2.pos, minic::Op::NotEqual, std::move($1), std::move($3)); };
relation: additive { $$ = std::move($1); }
| relation LT additive { $$ = minic::binary($2.pos, minic::Op::Less, std::move($1), std::move($3)); }
| relation GT additive { $$ = minic::binary($2.pos, minic::Op::Greater, std::move($1), std::move($3)); }
| relation LE additive { $$ = minic::binary($2.pos, minic::Op::LessEqual, std::move($1), std::move($3)); }
| relation GE additive { $$ = minic::binary($2.pos, minic::Op::GreaterEqual, std::move($1), std::move($3)); };
additive: multiplicative { $$ = std::move($1); }
| additive PLUS multiplicative { $$ = minic::binary($2.pos, minic::Op::Plus, std::move($1), std::move($3)); }
| additive MINUS multiplicative { $$ = minic::binary($2.pos, minic::Op::Minus, std::move($1), std::move($3)); };
multiplicative: unary { $$ = std::move($1); }
| multiplicative STAR unary { $$ = minic::binary($2.pos, minic::Op::Multiply, std::move($1), std::move($3)); }
| multiplicative SLASH unary { $$ = minic::binary($2.pos, minic::Op::Divide, std::move($1), std::move($3)); };
unary: primary { $$ = std::move($1); }
| PLUS unary { $$ = minic::unary($1.pos, minic::Op::Plus, std::move($2)); }
| MINUS unary { $$ = minic::unary($1.pos, minic::Op::Minus, std::move($2)); }
| NOT unary { $$ = minic::unary($1.pos, minic::Op::Not, std::move($2)); };
primary:
  INTEGER {
    int64_t value = 0;
    for (char c : $1.text) {
      value = value * 10 + (c - '0');
      if (value > 2147483647LL) throw minic::Diagnostic("parser", $1.pos, "integer literal exceeds INT32_MAX");
    }
    $$ = minic::literal($1.pos, value, minic::Type::Int);
  }
| TRUE { $$ = minic::literal($1.pos, 1, minic::Type::Bool); }
| FALSE { $$ = minic::literal($1.pos, 0, minic::Type::Bool); }
| IDENT { $$ = std::make_unique<minic::Expr>(minic::Expr::Kind::Name, $1.pos); $$->name = $1.text; }
| LP expression RP { $$ = std::move($2); }
;
%%
void minic::Parser::error(const std::string& message) {
  throw minic::Diagnostic("parser", ctx.last, message);
}
