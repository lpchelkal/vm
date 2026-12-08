#include "compiler/lexer.h"
#include "compiler/parser.h"

#include <cassert>
#include <iostream>
#include <stdexcept>

// Оставляем проверки активными и в Release-сборках, где NDEBUG отключает assert.
#undef assert
#define assert(condition)                                                     \
    do {                                                                      \
        if (!(condition)) {                                                   \
            throw std::runtime_error("assertion failed: " #condition);       \
        }                                                                     \
    } while (false)

int main() {
    using T = TokenType;
    std::vector<Token> tokens = {
        {T::Func, "func", 1},
        {T::Ident, "main", 1},
        {T::LParen, "(", 1},
        {T::RParen, ")", 1},
        {T::LBrace, "{", 1},
        {T::Var, "var", 2},
        {T::Ident, "x", 2},
        {T::Colon, ":", 2},
        {T::Ident, "int32", 2},
        {T::Assign, "=", 2},
        {T::Int, "1", 2},
        {T::Semicolon, "\n", 2},
        {T::Ident, "x", 3},
        {T::Assign, "=", 3},
        {T::Ident, "x", 3},
        {T::Add, "+", 3},
        {T::Int, "2", 3},
        {T::Semicolon, "\n", 3},
        {T::Return, "return", 4},
        {T::Ident, "x", 4},
        {T::Semicolon, "\n", 4},
        {T::RBrace, "}", 5},
        {T::Eof, "", 6},
    };

    const ast::Module module = Parser(std::move(tokens)).parse();
    assert(module.funcs.size() == 1);
    assert(module.funcs[0]->name == "main");
    assert(module.funcs[0]->body->body.size() == 3);
    assert(dynamic_cast<ast::VarDecl*>(module.funcs[0]->body->body[0].get()));
    assert(dynamic_cast<ast::Assign*>(module.funcs[0]->body->body[1].get()));
    assert(dynamic_cast<ast::Return*>(module.funcs[0]->body->body[2].get()));

    std::vector<Token> ifTokens = {
        {T::Func, "func", 1}, {T::Ident, "main", 1}, {T::LParen, "(", 1},
        {T::RParen, ")", 1}, {T::LBrace, "{", 1},
        {T::If, "if", 2}, {T::Ident, "x", 2}, {T::Lss, "<", 2},
        {T::Int, "10", 2}, {T::LBrace, "{", 2},
        {T::Return, "return", 3}, {T::Semicolon, "\n", 3}, {T::RBrace, "}", 4},
        {T::Else, "else", 4}, {T::If, "if", 4}, {T::Ident, "x", 4},
        {T::Eql, "==", 4}, {T::Int, "10", 4}, {T::LBrace, "{", 4},
        {T::Return, "return", 5}, {T::Semicolon, "\n", 5}, {T::RBrace, "}", 6},
        {T::Else, "else", 6}, {T::LBrace, "{", 6},
        {T::Return, "return", 7}, {T::Semicolon, "\n", 7}, {T::RBrace, "}", 8},
        {T::Semicolon, "\n", 8}, {T::RBrace, "}", 9}, {T::Eof, "", 10},
    };
    const ast::Module ifModule = Parser(std::move(ifTokens)).parse();
    auto* conditional = dynamic_cast<ast::If*>(ifModule.funcs[0]->body->body[0].get());
    assert(conditional != nullptr);
    assert(conditional->then->body.size() == 1);
    auto* elseIf = dynamic_cast<ast::If*>(conditional->elseBranch.get());
    assert(elseIf != nullptr);
    assert(dynamic_cast<ast::Block*>(elseIf->elseBranch.get()) != nullptr);

    std::vector<Token> forTokens = {
        {T::Func, "func", 1}, {T::Ident, "main", 1}, {T::LParen, "(", 1},
        {T::RParen, ")", 1}, {T::LBrace, "{", 1},
        {T::For, "for", 2}, {T::Ident, "x", 2}, {T::Lss, "<", 2},
        {T::Int, "5", 2}, {T::LBrace, "{", 2}, {T::RBrace, "}", 3},
        {T::Semicolon, "\n", 3},
        {T::For, "for", 4}, {T::Ident, "i", 4}, {T::Define, ":=", 4},
        {T::Int, "0", 4}, {T::Semicolon, ";", 4},
        {T::Ident, "i", 4}, {T::Lss, "<", 4}, {T::Int, "3", 4},
        {T::Semicolon, ";", 4}, {T::Ident, "i", 4}, {T::Assign, "=", 4},
        {T::Ident, "i", 4}, {T::Add, "+", 4}, {T::Int, "1", 4},
        {T::LBrace, "{", 4}, {T::RBrace, "}", 5},
        {T::Semicolon, "\n", 5}, {T::RBrace, "}", 6}, {T::Eof, "", 7},
    };
    const ast::Module forModule = Parser(std::move(forTokens)).parse();
    const auto& loopBody = forModule.funcs[0]->body->body;
    assert(loopBody.size() == 2);
    auto* conditionalFor = dynamic_cast<ast::For*>(loopBody[0].get());
    assert(conditionalFor != nullptr);
    assert(conditionalFor->cond && !conditionalFor->init && !conditionalFor->step);
    auto* countedFor = dynamic_cast<ast::For*>(loopBody[1].get());
    assert(countedFor != nullptr);
    assert(countedFor->init && countedFor->cond && countedFor->step);
    assert(dynamic_cast<ast::Define*>(countedFor->init.get()) != nullptr);
    assert(dynamic_cast<ast::Assign*>(countedFor->step.get()) != nullptr);

    const auto expectParseError = [](std::vector<Token> badTokens, int expectedLine) {
        try {
            (void)Parser(std::move(badTokens)).parse();
        } catch (const ParseError& error) {
            assert(error.line == expectedLine);
            return;
        }
        assert(false && "expected ParseError");
    };

    // Объявление без типа и начального значения.
    expectParseError({{T::Func, "func", 1}, {T::Ident, "main", 1},
                      {T::LParen, "(", 1}, {T::RParen, ")", 1},
                      {T::LBrace, "{", 1}, {T::Var, "var", 2},
                      {T::Ident, "x", 2}, {T::RBrace, "}", 3},
                      {T::Eof, "", 4}}, 2);

    // Переполнение целого литерала.
    expectParseError({{T::Func, "func", 1}, {T::Ident, "main", 1},
                      {T::LParen, "(", 1}, {T::RParen, ")", 1},
                      {T::LBrace, "{", 1}, {T::Return, "return", 2},
                      {T::Int, "999999999999999999999999999999", 2},
                      {T::RBrace, "}", 3}, {T::Eof, "", 4}}, 2);

    const auto expectParseErrorMessage = [](std::vector<Token> badTokens,
                                            int expectedLine,
                                            const std::string& expectedMessage) {
        try {
            (void)Parser(std::move(badTokens)).parse();
        } catch (const ParseError& error) {
            assert(error.line == expectedLine);
            assert(std::string(error.what()) == expectedMessage);
            return;
        }
        assert(false && "expected ParseError");
    };

    const auto makeExpressionTokens = [](TokenType expressionToken, std::string text) {
        return std::vector<Token>{{T::Func, "func", 1}, {T::Ident, "main", 1},
                                  {T::LParen, "(", 1}, {T::RParen, ")", 1},
                                  {T::LBrace, "{", 1}, {T::Return, "return", 2},
                                  {expressionToken, std::move(text), 2},
                                  {T::RBrace, "}", 3}, {T::Eof, "", 4}};
    };

    // Неподдерживаемые токены должны выдавать точную диагностику.
    for (const auto& [type, text] : std::vector<std::pair<T, std::string>>{
             {T::Float, "1.5"},       {T::String, "text"}, {T::True, "true"},
             {T::False, "false"},     {T::Break, "break"}, {T::Continue, "continue"},
             {T::Char, "x"},          {T::Nil, "nil"},     {T::Const, "const"},
             {T::Inc, "++"},           {T::Dec, "--"},       {T::LBrack, "["},
             {T::RBrack, "]"},         {T::Period, "."}}) {
        expectParseErrorMessage(makeExpressionTokens(type, text), 2,
                                "line 2: not supported yet: '" + text + "'");
    }

    // Illegal имеет отдельное сообщение с причиной.
    expectParseErrorMessage(makeExpressionTokens(T::Illegal, "@"), 2,
                            "line 2: illegal token: '@'");

    // Проверки ошибок для неверных целей присваивания и некорректного Eof.
    expectParseError({{T::Func, "func", 1}, {T::Ident, "main", 1},
                      {T::LParen, "(", 1}, {T::RParen, ")", 1},
                      {T::LBrace, "{", 1}, {T::Int, "1", 2},
                      {T::Assign, "=", 2}, {T::Int, "2", 2},
                      {T::RBrace, "}", 3}, {T::Eof, "", 4}}, 2);

    bool rejectedInteriorEof = false;
    try {
        (void)Parser({{T::Eof, "", 1}, {T::Eof, "", 1}});
    } catch (const std::invalid_argument&) {
        rejectedInteriorEof = true;
    }
    assert(rejectedInteriorEof);

    // Go: * связывается сильнее &, а & сильнее +; + и | на одном уровне,
    // ^ сильнее |. Проверяем соответствующие поддеревья AST.
    std::vector<Token> goPrecedenceTokens = {
        {T::Func, "func", 1}, {T::Ident, "main", 1}, {T::LParen, "(", 1},
        {T::RParen, ")", 1}, {T::LBrace, "{", 1}, {T::Return, "return", 2},
        {T::Ident, "a", 2}, {T::BitOr, "|", 2}, {T::Ident, "b", 2},
        {T::Add, "+", 2}, {T::Ident, "c", 2}, {T::Xor, "^", 2},
        {T::Ident, "d", 2}, {T::BitAnd, "&", 2}, {T::Ident, "e", 2},
        {T::Mul, "*", 2}, {T::Ident, "f", 2}, {T::RBrace, "}", 3}, {T::Eof, "", 4},
    };
    const ast::Module goPrecedenceModule = Parser(std::move(goPrecedenceTokens)).parse();
    auto* precedenceReturn = dynamic_cast<ast::Return*>(goPrecedenceModule.funcs[0]->body->body[0].get());
    auto* outerOr = precedenceReturn ? dynamic_cast<ast::Binary*>(precedenceReturn->value.get()) : nullptr;
    assert(outerOr && outerOr->op == T::BitOr);
    auto* rightAdd = dynamic_cast<ast::Binary*>(outerOr->right.get());
    assert(rightAdd && rightAdd->op == T::Add);
    auto* rightXor = dynamic_cast<ast::Binary*>(rightAdd->right.get());
    assert(rightXor && rightXor->op == T::Xor);
    auto* rightAnd = dynamic_cast<ast::Binary*>(rightXor->right.get());
    assert(rightAnd && rightAnd->op == T::BitAnd);
    auto* rightMul = dynamic_cast<ast::Binary*>(rightAnd->right.get());
    assert(rightMul && rightMul->op == T::Mul);

    // Пустой модуль допустим.
    const ast::Module emptyModule = Parser({{T::Eof, "", 1}}).parse();
    assert(emptyModule.funcs.empty());

    // Проверяем приоритет: && сильнее ||, а * сильнее +.
    std::vector<Token> precedenceTokens = {
        {T::Func, "func", 1}, {T::Ident, "main", 1}, {T::LParen, "(", 1},
        {T::RParen, ")", 1}, {T::LBrace, "{", 1},
        {T::Return, "return", 2},
        {T::Ident, "a", 2}, {T::LOr, "||", 2},
        {T::Ident, "b", 2}, {T::LAnd, "&&", 2},
        {T::Ident, "c", 2}, {T::Eql, "==", 2},
        {T::Ident, "d", 2}, {T::Add, "+", 2},
        {T::Ident, "e", 2}, {T::Mul, "*", 2}, {T::Ident, "f", 2},
        {T::Semicolon, "\\n", 2}, {T::RBrace, "}", 3}, {T::Eof, "", 4},
    };
    const ast::Module precedenceModule = Parser(std::move(precedenceTokens)).parse();
    auto* root = dynamic_cast<ast::Return*>(precedenceModule.funcs[0]->body->body[0].get());
    assert(root != nullptr);
    auto* orExpr = dynamic_cast<ast::Binary*>(root->value.get());
    assert(orExpr && orExpr->op == T::LOr);
    auto* andExpr = dynamic_cast<ast::Binary*>(orExpr->right.get());
    assert(andExpr && andExpr->op == T::LAnd);
    auto* compare = dynamic_cast<ast::Binary*>(andExpr->right.get());
    assert(compare && compare->op == T::Eql);
    auto* add = dynamic_cast<ast::Binary*>(compare->right.get());
    assert(add && add->op == T::Add);
    auto* multiply = dynamic_cast<ast::Binary*>(add->right.get());
    assert(multiply && multiply->op == T::Mul);

    // Бинарные арифметические операторы одного уровня группируются слева.
    std::vector<Token> assocTokens = {
        {T::Func, "func", 1}, {T::Ident, "main", 1}, {T::LParen, "(", 1},
        {T::RParen, ")", 1}, {T::LBrace, "{", 1}, {T::Return, "return", 2},
        {T::Int, "10", 2}, {T::Sub, "-", 2}, {T::Int, "3", 2},
        {T::Sub, "-", 2}, {T::Int, "2", 2}, {T::RBrace, "}", 3}, {T::Eof, "", 4},
    };
    const ast::Module assocModule = Parser(std::move(assocTokens)).parse();
    auto* assocReturn = dynamic_cast<ast::Return*>(assocModule.funcs[0]->body->body[0].get());
    auto* outerSub = dynamic_cast<ast::Binary*>(assocReturn->value.get());
    assert(outerSub && outerSub->op == T::Sub);
    assert(dynamic_cast<ast::Binary*>(outerSub->left.get()) != nullptr);

    std::cout << "parser smoke test passed\\n";
}
