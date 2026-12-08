#include "compiler/parser.h"

#include <stdexcept>

namespace {
using T = TokenType;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

std::vector<Token> tokensForFunction(std::vector<Token> statements) {
    std::vector<Token> tokens = {
        {T::Func, "func", 1}, {T::Ident, "main", 1}, {T::LParen, "(", 1},
        {T::RParen, ")", 1}, {T::LBrace, "{", 1},
    };
    tokens.insert(tokens.end(), statements.begin(), statements.end());
    tokens.push_back({T::RBrace, "}", 99});
    tokens.push_back({T::Eof, "", 100});
    return tokens;
}

void expectCompositeConditionRejected(std::vector<Token> statement) {
    try {
        (void)Parser(tokensForFunction(std::move(statement))).parse();
    } catch (const ParseError&) {
        return;
    }
    throw std::runtime_error("composite literal without parentheses was accepted in a condition");
}
}  // namespace

int main() {
    std::vector<Token> tokens = {
        {T::Package, "package", 1}, {T::Ident, "main", 1}, {T::Semicolon, "\n", 1},
        {T::Import, "import", 2}, {T::String, "fmt", 2}, {T::Semicolon, "\n", 2},
        {T::Import, "import", 3}, {T::LParen, "(", 3}, {T::String, "math", 4},
        {T::Semicolon, "\n", 4}, {T::String, "os", 5}, {T::Semicolon, "\n", 5},
        {T::RParen, ")", 6}, {T::Semicolon, "\n", 6},
        {T::Struct, "struct", 7}, {T::Ident, "Point", 7}, {T::LBrace, "{", 7},
        {T::Ident, "x", 7}, {T::Ident, "int", 7}, {T::Semicolon, ";", 7},
        {T::Ident, "y", 7}, {T::Ident, "int", 7}, {T::RBrace, "}", 7},
        {T::Semicolon, "\n", 7},
        {T::Func, "func", 8}, {T::Ident, "inspect", 8}, {T::LParen, "(", 8},
        {T::Ident, "n", 8}, {T::Colon, ":", 8}, {T::Ident, "int64", 8},
        {T::Comma, ",", 8}, {T::Ident, "m", 8}, {T::Ident, "int64", 8},
        {T::RParen, ")", 8}, {T::Ident, "int64", 8}, {T::LBrace, "{", 8},
        {T::Var, "var", 9}, {T::Ident, "oldStyle", 9}, {T::Colon, ":", 9},
        {T::Ident, "int32", 9}, {T::Assign, "=", 9}, {T::Int, "1", 9},
        {T::Semicolon, "\n", 9}, {T::Var, "var", 10}, {T::Ident, "goStyle", 10},
        {T::Ident, "int64", 10}, {T::Assign, "=", 10}, {T::Int, "2", 10},
        {T::Semicolon, "\n", 10}, {T::Return, "return", 11}, {T::Ident, "oldStyle", 11},
        {T::Add, "+", 11}, {T::Ident, "goStyle", 11}, {T::RBrace, "}", 12},
        {T::Semicolon, "\n", 12},
        {T::Func, "func", 13}, {T::Ident, "main", 13}, {T::LParen, "(", 13},
        {T::RParen, ")", 13}, {T::LBrace, "{", 13},
        {T::Ident, "p", 14}, {T::Define, ":=", 14}, {T::Ident, "Point", 14},
        {T::LBrace, "{", 14}, {T::Int, "1", 14}, {T::Comma, ",", 14},
        {T::Int, "2", 14}, {T::RBrace, "}", 14}, {T::Semicolon, "\n", 14},
        {T::Ident, "q", 15}, {T::Define, ":=", 15}, {T::BitAnd, "&", 15},
        {T::Ident, "Point", 15}, {T::LBrace, "{", 15}, {T::Int, "3", 15},
        {T::Comma, ",", 15}, {T::Int, "4", 15}, {T::RBrace, "}", 15},
        {T::Semicolon, "\n", 15},
        {T::Ident, "ok", 16}, {T::Define, ":=", 16}, {T::True, "true", 16},
        {T::Semicolon, "\n", 16}, {T::Ident, "no", 17}, {T::Define, ":=", 17},
        {T::False, "false", 17}, {T::Semicolon, "\n", 17},
        {T::Ident, "f", 18}, {T::Define, ":=", 18}, {T::Float, "1.5", 18},
        {T::Semicolon, "\n", 18}, {T::Ident, "g", 19}, {T::Define, ":=", 19},
        {T::Float, "2e10", 19}, {T::Semicolon, "\n", 19},
        {T::Ident, "p", 20}, {T::Period, ".", 20}, {T::Ident, "x", 20},
        {T::Inc, "++", 20}, {T::Semicolon, "\n", 20},
        {T::Ident, "p", 21}, {T::Period, ".", 21}, {T::Ident, "x", 21},
        {T::AddAssign, "+=", 21}, {T::Int, "3", 21}, {T::Semicolon, "\n", 21},
        {T::Ident, "p", 22}, {T::Period, ".", 22}, {T::Ident, "x", 22},
        {T::Assign, "=", 22}, {T::Ident, "p", 22}, {T::Period, ".", 22},
        {T::Ident, "x", 22}, {T::Shl, "<<", 22}, {T::Int, "1", 22},
        {T::Semicolon, "\n", 22},
        {T::If, "if", 23}, {T::Ident, "p", 23}, {T::Period, ".", 23},
        {T::Ident, "x", 23}, {T::Eql, "==", 23}, {T::Int, "1", 23},
        {T::LBrace, "{", 23}, {T::Ident, "p", 23}, {T::Period, ".", 23},
        {T::Ident, "x", 23}, {T::Assign, "=", 23}, {T::Int, "2", 23},
        {T::RBrace, "}", 23}, {T::Semicolon, "\n", 23},
        {T::Break, "break", 24}, {T::Semicolon, "\n", 24},
        {T::Continue, "continue", 25}, {T::Semicolon, "\n", 25},
        {T::For, "for", 26}, {T::LBrace, "{", 26}, {T::Break, "break", 26},
        {T::RBrace, "}", 26}, {T::Semicolon, "\n", 26},
        {T::For, "for", 27}, {T::Ident, "p", 27}, {T::Period, ".", 27},
        {T::Ident, "x", 27}, {T::Eql, "==", 27}, {T::Int, "1", 27},
        {T::LBrace, "{", 27}, {T::RBrace, "}", 27}, {T::Semicolon, "\n", 27},
        {T::If, "if", 28}, {T::Ident, "ok", 28}, {T::LAnd, "&&", 28},
        {T::Ident, "no", 28}, {T::LOr, "||", 28}, {T::True, "true", 28},
        {T::LBrace, "{", 28}, {T::Ident, "print", 28}, {T::LParen, "(", 28},
        {T::Ident, "p", 28}, {T::Period, ".", 28}, {T::Ident, "x", 28},
        {T::RParen, ")", 28}, {T::RBrace, "}", 28}, {T::Semicolon, "\n", 28},
        {T::RBrace, "}", 29}, {T::Eof, "", 30},
    };

    ast::Module module = Parser(std::move(tokens)).parse();
    require(module.imports.size() == 3, "imports were not parsed");
    require(module.structs.size() == 1, "struct was not parsed");
    require(module.structs[0].fields.size() == 2, "struct fields were not parsed");
    require(module.funcs.size() == 2, "functions were not parsed");
    require(module.funcs[0]->params.size() == 2, "both parameter syntaxes should parse");
    const auto& inspectBody = module.funcs[0]->body->body;
    require(inspectBody.size() == 3, "typed variable declarations should parse");
    require(dynamic_cast<ast::VarDecl*>(inspectBody[0].get())->type != nullptr,
            "colon-style typed var declaration was not parsed");
    require(dynamic_cast<ast::VarDecl*>(inspectBody[1].get())->type != nullptr,
            "Go-style typed var declaration was not parsed");

    const auto& body = module.funcs[1]->body->body;
    require(body.size() == 15, "unexpected function statement count");
    auto* valueDef = dynamic_cast<ast::Define*>(body[0].get());
    require(valueDef != nullptr, "first statement should be :=");
    auto* composite = dynamic_cast<ast::CompositeLit*>(valueDef->value.get());
    require(composite && !composite->addressOf && composite->elements.size() == 2,
            "typed composite literal was not parsed");
    auto* pointerDef = dynamic_cast<ast::Define*>(body[1].get());
    auto* pointerLiteral = pointerDef ? dynamic_cast<ast::CompositeLit*>(pointerDef->value.get()) : nullptr;
    require(pointerLiteral && pointerLiteral->addressOf, "address composite literal was not parsed");
    require(dynamic_cast<ast::BoolLit*>(dynamic_cast<ast::Define*>(body[2].get())->value.get()),
            "true literal was not parsed");
    require(dynamic_cast<ast::BoolLit*>(dynamic_cast<ast::Define*>(body[3].get())->value.get()),
            "false literal was not parsed");
    require(dynamic_cast<ast::FloatLit*>(dynamic_cast<ast::Define*>(body[4].get())->value.get()),
            "decimal float was not parsed");
    require(dynamic_cast<ast::FloatLit*>(dynamic_cast<ast::Define*>(body[5].get())->value.get()),
            "exponent float was not parsed");

    auto* increment = dynamic_cast<ast::Assign*>(body[6].get());
    require(increment && dynamic_cast<ast::Binary*>(increment->value.get()),
            "postfix ++ should expand to Assign(Binary)");
    auto* compound = dynamic_cast<ast::Assign*>(body[7].get());
    require(compound && dynamic_cast<ast::Binary*>(compound->value.get()),
            "compound assignment should expand to Assign(Binary)");
    auto* fieldAssign = dynamic_cast<ast::Assign*>(body[8].get());
    auto* fieldTarget = fieldAssign ? dynamic_cast<ast::Selector*>(fieldAssign->target.get()) : nullptr;
    auto* shift = fieldAssign ? dynamic_cast<ast::Binary*>(fieldAssign->value.get()) : nullptr;
    require(fieldTarget && fieldTarget->field == "x" &&
                dynamic_cast<ast::Ident*>(fieldTarget->object.get()),
            "p.x assignment target should be Selector");
    require(shift && shift->op == T::Shl, "shift expression missing");
    auto* readSelector = dynamic_cast<ast::Selector*>(shift->left.get());
    require(readSelector && readSelector->field == "x", "p.x expression should be Selector");

    auto* ifSelector = dynamic_cast<ast::If*>(body[9].get());
    auto* ifCompare = ifSelector ? dynamic_cast<ast::Binary*>(ifSelector->cond.get()) : nullptr;
    require(ifCompare && ifCompare->op == T::Eql &&
                dynamic_cast<ast::Selector*>(ifCompare->left.get()),
            "p.x should parse as Selector in an if condition");
    auto* assignmentInIf = dynamic_cast<ast::Assign*>(ifSelector->then->body[0].get());
    require(assignmentInIf && dynamic_cast<ast::Selector*>(assignmentInIf->target.get()),
            "p.x = value should be accepted");
    require(dynamic_cast<ast::Break*>(body[10].get()), "break was not parsed");
    require(dynamic_cast<ast::Continue*>(body[11].get()), "continue was not parsed");
    auto* infiniteFor = dynamic_cast<ast::For*>(body[12].get());
    require(infiniteFor && infiniteFor->cond == nullptr, "for {} should have null condition");
    auto* selectorFor = dynamic_cast<ast::For*>(body[13].get());
    auto* forCompare = selectorFor ? dynamic_cast<ast::Binary*>(selectorFor->cond.get()) : nullptr;
    require(forCompare && dynamic_cast<ast::Selector*>(forCompare->left.get()),
            "p.x should parse as Selector in a for condition");

    expectCompositeConditionRejected({
        {T::If, "if", 1}, {T::Ident, "Point", 1}, {T::LBrace, "{", 1},
        {T::Int, "1", 1}, {T::RBrace, "}", 1}, {T::Eql, "==", 1},
        {T::Ident, "p", 1}, {T::LBrace, "{", 1}, {T::RBrace, "}", 1},
    });
    expectCompositeConditionRejected({
        {T::For, "for", 1}, {T::Ident, "Point", 1}, {T::LBrace, "{", 1},
        {T::Int, "1", 1}, {T::RBrace, "}", 1}, {T::Eql, "==", 1},
        {T::Ident, "p", 1}, {T::LBrace, "{", 1}, {T::RBrace, "}", 1},
    });
}
