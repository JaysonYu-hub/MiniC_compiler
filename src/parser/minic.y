%skeleton "lalr1.cc"
%require "3.0"
%define api.namespace {minic}
%define api.parser.class {Parser}
%define parse.error verbose

%parse-param { minic::ParseContext& ctx }
%lex-param { minic::ParseContext& ctx }

%code requires {
    #include "parser/driver.hpp"
}

%code provides {
    int yylex(minic::Parser::semantic_type* yylval, minic::ParseContext& ctx);
}

%union {
    // token_val 借用 Token 列表里的文本和位置，不负责释放。
    const minic::Lexeme* token_val;
    minic::Type type_val;
    minic::ExprAST* expr_val;
    minic::StmtAST* stmt_val;
    minic::BlockAST* block_val;
    minic::VarDefAST* var_def;
    std::vector<std::unique_ptr<minic::StmtAST>>* stmt_list;
    std::vector<std::unique_ptr<minic::VarDefAST>>* var_list;
}

%token <token_val> IDENT INTEGER INT BOOL TRUE FALSE IF ELSE WHILE RETURN
%token <token_val> PLUS MINUS STAR SLASH LT GT LE GE EQ NE AND OR NOT ASSIGN
%token <token_val> LP RP LB RB SEMI COMMA

%type <type_val> BType
%type <block_val> Block
%type <stmt_val> BlockItem VarDecl Stmt MatchedStmt UnmatchedStmt
%type <stmt_list> BlockItemList NonemptyItemList
%type <var_def> VarDef
%type <var_list> VarDefList
%type <expr_val> Exp PrimaryExp UnaryExp MulExp AddExp RelExp EqExp LAndExp LOrExp

// 错误或异常发生时，Bison 会丢弃栈中尚未接管的节点。
// 列表自身持有 unique_ptr，因此 delete 列表也会释放其中的节点。
%destructor { delete $$; } <expr_val> <stmt_val> <block_val> <var_def>
%destructor { delete $$; } <stmt_list> <var_list>

%%
CompUnit
    : NonemptyItemList
    {
        auto items = std::unique_ptr<std::vector<std::unique_ptr<minic::StmtAST>>>($1);
        $1 = nullptr;
        ctx.program.root = std::make_unique<minic::BlockAST>(
            std::move(*items), minic::Position{});
    }
    | %empty
    {
        ctx.program.root = std::make_unique<minic::BlockAST>(
            std::vector<std::unique_ptr<minic::StmtAST>>{}, minic::Position{});
    }
    | BType IDENT LP RP Block
    {
        if ($1 != minic::Type::Int || $2->text != "main") {
            throw minic::Diagnostic("parser", $2->pos, "only int main() is supported");
        }
        ctx.program.hasMain = true;
        ctx.program.root.reset($5);
        $5 = nullptr;
    }
    ;

BlockItemList
    : %empty
    {
        $$ = new std::vector<std::unique_ptr<minic::StmtAST>>();
    }
    | BlockItemList BlockItem
    {
        auto item = std::unique_ptr<minic::StmtAST>($2);
        $2 = nullptr;
        $1->push_back(std::move(item));
        $$ = $1;
        $1 = nullptr;
    }
    ;

NonemptyItemList
    : BlockItem
    {
        auto item = std::unique_ptr<minic::StmtAST>($1);
        $1 = nullptr;
        auto items = std::make_unique<std::vector<std::unique_ptr<minic::StmtAST>>>();
        items->push_back(std::move(item));
        $$ = items.release();
    }
    | NonemptyItemList BlockItem
    {
        auto item = std::unique_ptr<minic::StmtAST>($2);
        $2 = nullptr;
        $1->push_back(std::move(item));
        $$ = $1;
        $1 = nullptr;
    }
    ;

BlockItem
    : VarDecl
    {
        $$ = $1;
        $1 = nullptr;
    }
    | Stmt
    {
        $$ = $1;
        $1 = nullptr;
    }
    ;

Block
    : LB BlockItemList RB
    {
        auto items = std::unique_ptr<std::vector<std::unique_ptr<minic::StmtAST>>>($2);
        $2 = nullptr;
        // 这里只构造块，不进入作用域；作用域在语义分析阶段维护。
        $$ = new minic::BlockAST(std::move(*items), $1->pos);
    }
    ;

BType
    : INT
    {
        $$ = minic::Type::Int;
    }
    | BOOL
    {
        $$ = minic::Type::Bool;
    }
    ;

VarDecl
    : BType VarDefList SEMI
    {
        auto definitions = std::unique_ptr<std::vector<std::unique_ptr<minic::VarDefAST>>>($2);
        $2 = nullptr;
        const auto position = definitions->front()->pos;
        $$ = new minic::VarDeclAST($1, std::move(*definitions), position);
    }
    ;

VarDefList
    : VarDef
    {
        auto definition = std::unique_ptr<minic::VarDefAST>($1);
        $1 = nullptr;
        auto definitions = std::make_unique<std::vector<std::unique_ptr<minic::VarDefAST>>>();
        definitions->push_back(std::move(definition));
        $$ = definitions.release();
    }
    | VarDefList COMMA VarDef
    {
        auto definition = std::unique_ptr<minic::VarDefAST>($3);
        $3 = nullptr;
        $1->push_back(std::move(definition));
        $$ = $1;
        $1 = nullptr;
    }
    ;

VarDef
    : IDENT
    {
        $$ = new minic::VarDefAST($1->text, nullptr, $1->pos);
    }
    | IDENT ASSIGN Exp
    {
        auto initializer = std::unique_ptr<minic::ExprAST>($3);
        $3 = nullptr;
        $$ = new minic::VarDefAST($1->text, std::move(initializer), $1->pos);
    }
    ;

// 沿用课程的匹配/未匹配语句写法，让 else 结合最近的未匹配 if。
Stmt
    : MatchedStmt
    {
        $$ = $1;
        $1 = nullptr;
    }
    | UnmatchedStmt
    {
        $$ = $1;
        $1 = nullptr;
    }
    ;

MatchedStmt
    : Block
    {
        $$ = $1;
        $1 = nullptr;
    }
    | SEMI
    {
        $$ = new minic::EmptyStmtAST($1->pos);
    }
    | IDENT ASSIGN Exp SEMI
    {
        auto expression = std::unique_ptr<minic::ExprAST>($3);
        $3 = nullptr;
        auto target = std::make_unique<minic::LValAST>($1->text, $1->pos);
        $$ = new minic::AssignAST(std::move(target), std::move(expression), $1->pos);
    }
    | IF LP Exp RP MatchedStmt ELSE MatchedStmt
    {
        auto condition = std::unique_ptr<minic::ExprAST>($3);
        auto thenStatement = std::unique_ptr<minic::StmtAST>($5);
        auto elseStatement = std::unique_ptr<minic::StmtAST>($7);
        $3 = nullptr;
        $5 = nullptr;
        $7 = nullptr;
        $$ = new minic::IfElseAST(
            std::move(condition), std::move(thenStatement), std::move(elseStatement), $1->pos);
    }
    | WHILE LP Exp RP MatchedStmt
    {
        auto condition = std::unique_ptr<minic::ExprAST>($3);
        auto body = std::unique_ptr<minic::StmtAST>($5);
        $3 = nullptr;
        $5 = nullptr;
        $$ = new minic::WhileAST(std::move(condition), std::move(body), $1->pos);
    }
    | RETURN Exp SEMI
    {
        auto expression = std::unique_ptr<minic::ExprAST>($2);
        $2 = nullptr;
        $$ = new minic::ReturnAST(std::move(expression), $1->pos);
    }
    ;

UnmatchedStmt
    : IF LP Exp RP Stmt
    {
        auto condition = std::unique_ptr<minic::ExprAST>($3);
        auto thenStatement = std::unique_ptr<minic::StmtAST>($5);
        $3 = nullptr;
        $5 = nullptr;
        $$ = new minic::IfElseAST(
            std::move(condition), std::move(thenStatement), nullptr, $1->pos);
    }
    | IF LP Exp RP MatchedStmt ELSE UnmatchedStmt
    {
        auto condition = std::unique_ptr<minic::ExprAST>($3);
        auto thenStatement = std::unique_ptr<minic::StmtAST>($5);
        auto elseStatement = std::unique_ptr<minic::StmtAST>($7);
        $3 = nullptr;
        $5 = nullptr;
        $7 = nullptr;
        $$ = new minic::IfElseAST(
            std::move(condition), std::move(thenStatement), std::move(elseStatement), $1->pos);
    }
    | WHILE LP Exp RP UnmatchedStmt
    {
        // while 的语句体也可能是尚未匹配 else 的 if，不能遗漏这一支。
        auto condition = std::unique_ptr<minic::ExprAST>($3);
        auto body = std::unique_ptr<minic::StmtAST>($5);
        $3 = nullptr;
        $5 = nullptr;
        $$ = new minic::WhileAST(std::move(condition), std::move(body), $1->pos);
    }
    ;

Exp
    : LOrExp
    {
        $$ = $1;
        $1 = nullptr;
    }
    ;

LOrExp
    : LAndExp
    {
        $$ = $1;
        $1 = nullptr;
    }
    | LOrExp OR LAndExp
    {
        // 先接管子节点并清空栈指针，异常清理时不会重复释放。
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::Or, $2->pos);
    }
    ;

LAndExp
    : EqExp
    {
        $$ = $1;
        $1 = nullptr;
    }
    | LAndExp AND EqExp
    {
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::And, $2->pos);
    }
    ;

EqExp
    : RelExp
    {
        $$ = $1;
        $1 = nullptr;
    }
    | EqExp EQ RelExp
    {
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::Equal, $2->pos);
    }
    | EqExp NE RelExp
    {
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::NotEqual, $2->pos);
    }
    ;

RelExp
    : AddExp
    {
        $$ = $1;
        $1 = nullptr;
    }
    | RelExp LT AddExp
    {
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::Less, $2->pos);
    }
    | RelExp GT AddExp
    {
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::Greater, $2->pos);
    }
    | RelExp LE AddExp
    {
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::LessEqual, $2->pos);
    }
    | RelExp GE AddExp
    {
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::GreaterEqual, $2->pos);
    }
    ;

AddExp
    : MulExp
    {
        $$ = $1;
        $1 = nullptr;
    }
    | AddExp PLUS MulExp
    {
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::Plus, $2->pos);
    }
    | AddExp MINUS MulExp
    {
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::Minus, $2->pos);
    }
    ;

MulExp
    : UnaryExp
    {
        $$ = $1;
        $1 = nullptr;
    }
    | MulExp STAR UnaryExp
    {
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::Multiply, $2->pos);
    }
    | MulExp SLASH UnaryExp
    {
        auto left = std::unique_ptr<minic::ExprAST>($1);
        auto right = std::unique_ptr<minic::ExprAST>($3);
        $1 = nullptr;
        $3 = nullptr;
        $$ = new minic::BinaryExprAST(
            std::move(left), std::move(right), minic::Op::Divide, $2->pos);
    }
    ;

UnaryExp
    : PrimaryExp
    {
        $$ = $1;
        $1 = nullptr;
    }
    | PLUS UnaryExp
    {
        auto operand = std::unique_ptr<minic::ExprAST>($2);
        $2 = nullptr;
        $$ = new minic::UnaryExprAST(std::move(operand), minic::Op::Plus, $1->pos);
    }
    | MINUS UnaryExp
    {
        auto operand = std::unique_ptr<minic::ExprAST>($2);
        $2 = nullptr;
        $$ = new minic::UnaryExprAST(std::move(operand), minic::Op::Minus, $1->pos);
    }
    | NOT UnaryExp
    {
        auto operand = std::unique_ptr<minic::ExprAST>($2);
        $2 = nullptr;
        $$ = new minic::UnaryExprAST(std::move(operand), minic::Op::Not, $1->pos);
    }
    ;

PrimaryExp
    : INTEGER
    {
        int64_t value = 0;
        for (char digit : $1->text) {
            value = value * 10 + (digit - '0');
            if (value > 2147483647LL) {
                throw minic::Diagnostic("parser", $1->pos, "integer literal exceeds INT32_MAX");
            }
        }
        $$ = new minic::PrimaryExprAST(value, minic::Type::Int, $1->pos);
    }
    | TRUE
    {
        $$ = new minic::PrimaryExprAST(1, minic::Type::Bool, $1->pos);
    }
    | FALSE
    {
        $$ = new minic::PrimaryExprAST(0, minic::Type::Bool, $1->pos);
    }
    | IDENT
    {
        $$ = new minic::LValAST($1->text, $1->pos);
    }
    | LP Exp RP
    {
        // 括号已经影响树的结构，不需要额外建立括号节点。
        $$ = $2;
        $2 = nullptr;
    }
    ;
%%
void minic::Parser::error(const std::string& message) {
    throw minic::Diagnostic("parser", ctx.last, message);
}
