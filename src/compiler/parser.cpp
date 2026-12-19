#include "parser.h"

#include <charconv>
#include <cmath>

Parser::Parser(std::vector<Token> tokens)
    : tokens(std::move(tokens)) {
    if (this->tokens.empty()) {
        throw std::invalid_argument("tokens are empty");
    }
    if (this->tokens.back().type != TokenType::Eof) {
        throw std::invalid_argument("token stream must end with Eof");
    }
    for (size_t i = 0; i + 1 < this->tokens.size(); ++i) {
        if (this->tokens[i].type == TokenType::Eof) {
            throw std::invalid_argument("Eof may only appear as the final token");
        }
    }
}

const Token& Parser::peek() const {
    return tokens[pos];
}

const Token& Parser::advance() {
    if (tokens[pos].type != TokenType::Eof) {
        return tokens[pos++];
    }
    return tokens[pos];
}

bool Parser::match(TokenType t) {
    if (!check(t)) {
        return false;
    }
    advance();
    return true;
}

const Token& Parser::expect(TokenType t, const std::string& what) {
    if (check(t)) {
        return advance();
    }
    throw ParseError("expected " + what, peek().line);
}

ast::Module Parser::parse() {
    ast::Module module;
    while (match(TokenType::Semicolon)) {
    }
    if (match(TokenType::Package)) {
        expect(TokenType::Ident, "package name");
        while (match(TokenType::Semicolon)) {
        }
    }
    while (match(TokenType::Import)) {
        parseImport(module);
        while (match(TokenType::Semicolon)) {
        }
    }
    while (!check(TokenType::Eof)) {
        if (check(TokenType::Type)) {
            module.structs.push_back(parseStruct());
        } else {
            module.funcs.push_back(parseFunc());
        }
        while (match(TokenType::Semicolon)) {
        }
    }
    return module;
}

std::unique_ptr<ast::Func> Parser::parseFunc() {
    const Token& funcToken = expect(TokenType::Func, "'func'");
    const Token& name = expect(TokenType::Ident, "function name");
    auto func = std::make_unique<ast::Func>();
    func->name = name.text;
    func->line = funcToken.line;
    expect(TokenType::LParen, "'('");
    if (!check(TokenType::RParen)) {
        do {
            func->params.push_back(parseParam());
        } while (match(TokenType::Comma));
    }
    expect(TokenType::RParen, "')'");
    if (check(TokenType::Ident) || check(TokenType::Mul)) {
        func->result = parseType();
    }
    func->body = parseBlock();
    return func;
}

ast::Param Parser::parseParam() {
    const Token& name = expect(TokenType::Ident, "parameter name");
    ast::Param param;
    param.name = name.text;
    param.line = name.line;
    param.type = parseType();
    return param;
}

ast::TypePtr Parser::parseType() {
    if (check(TokenType::Mul)) {
        const Token& star = advance();
        auto type = std::make_unique<ast::PointerType>();
        type->line = star.line;
        type->elem = parseType();
        return type;
    }
    const Token& name = expect(TokenType::Ident, "type name");
    auto type = std::make_unique<ast::NamedType>();
    type->name = name.text;
    type->line = name.line;
    return type;
}

ast::StructDecl Parser::parseStruct() {
    const Token& keyword = expect(TokenType::Type, "'type'");
    const Token& name = expect(TokenType::Ident, "type name");
    expect(TokenType::Struct, "'struct'");
    ast::StructDecl result;
    result.name = name.text;
    result.line = keyword.line;
    expect(TokenType::LBrace, "'{' after struct name");
    while (match(TokenType::Semicolon)) {
    }
    while (!check(TokenType::RBrace) && !check(TokenType::Eof)) {
        const Token& fieldName = expect(TokenType::Ident, "field name");
        ast::StructField field;
        field.name = fieldName.text;
        field.line = fieldName.line;
        field.type = parseType();
        result.fields.push_back(std::move(field));
        if (!check(TokenType::RBrace) && !check(TokenType::Eof) &&
            !match(TokenType::Semicolon)) {
            throw ParseError("expected ';' or line break between struct fields", peek().line);
        }
        while (match(TokenType::Semicolon)) {
        }
    }
    expect(TokenType::RBrace, "'}' after struct fields");
    return result;
}

void Parser::parseImport(ast::Module& module) {
    if (match(TokenType::LParen)) {
        while (!check(TokenType::RParen) && !check(TokenType::Eof)) {
            const Token& path = expect(TokenType::String, "import path string");
            module.imports.push_back({path.text, path.line});
            if (!check(TokenType::RParen) && !match(TokenType::Semicolon)) {
                throw ParseError("expected line break or ')' after import path", peek().line);
            }
            while (match(TokenType::Semicolon)) {
            }
        }
        expect(TokenType::RParen, "')' after imports");
    } else {
        const Token& path = expect(TokenType::String, "import path string");
        module.imports.push_back({path.text, path.line});
    }
}

std::unique_ptr<ast::Block> Parser::parseBlock() {
    const Token& open = expect(TokenType::LBrace, "'{'");
    auto block = std::make_unique<ast::Block>();
    block->line = open.line;
    while (match(TokenType::Semicolon)) {
    }
    while (!check(TokenType::RBrace) && !check(TokenType::Eof)) {
        block->body.push_back(parseStatement());
        if (!check(TokenType::RBrace) && !check(TokenType::Eof) && !match(TokenType::Semicolon)) {
            throw ParseError("expected ';' or line break between statements", peek().line);
        }
        while (match(TokenType::Semicolon)) {
        }
    }
    expect(TokenType::RBrace, "'}'");
    return block;
}

ast::StmtPtr Parser::parseStatement() {
    if (check(TokenType::Var)) return parseVarDecl();
    if (check(TokenType::Return)) return parseReturn();
    if (check(TokenType::Break)) {
        const Token& token = advance();
        auto stmt = std::make_unique<ast::Break>();
        stmt->line = token.line;
        return stmt;
    }
    if (check(TokenType::Continue)) {
        const Token& token = advance();
        auto stmt = std::make_unique<ast::Continue>();
        stmt->line = token.line;
        return stmt;
    }
    if (check(TokenType::If)) return parseIf();
    if (check(TokenType::For)) return parseFor();
    if (check(TokenType::LBrace)) return parseBlock();
    return parseSimple();
}

ast::StmtPtr Parser::parseIf() {
    const Token& keyword = expect(TokenType::If, "'if'");
    auto stmt = std::make_unique<ast::If>();
    stmt->line = keyword.line;
    const bool oldComposite = allowCompositeLiterals;
    allowCompositeLiterals = false;
    stmt->cond = parseExpr();
    allowCompositeLiterals = oldComposite;
    stmt->then = parseBlock();
    if (match(TokenType::Else)) {
        stmt->elseBranch = check(TokenType::If) ? parseIf() : parseBlock();
    }
    return stmt;
}

ast::StmtPtr Parser::parseFor() {
    const Token& keyword = expect(TokenType::For, "'for'");
    auto stmt = std::make_unique<ast::For>();
    stmt->line = keyword.line;
    if (check(TokenType::LBrace)) {
        stmt->body = parseBlock();
        return stmt;
    }
    if (check(TokenType::Ident) || check(TokenType::Var)) {
        const size_t start = pos;
        ast::StmtPtr init = check(TokenType::Var) ? parseVarDecl() : parseSimple();
        if (match(TokenType::Semicolon)) {
            stmt->init = std::move(init);
            stmt->cond = parseExpr();
            expect(TokenType::Semicolon, "';' after for condition");
            stmt->step = parseSimple();
            stmt->body = parseBlock();
            return stmt;
        }
        pos = start;
    }
    const bool oldComposite = allowCompositeLiterals;
    allowCompositeLiterals = false;
    stmt->cond = parseExpr();
    allowCompositeLiterals = oldComposite;
    stmt->body = parseBlock();
    return stmt;
}

ast::StmtPtr Parser::parseVarDecl() {
    const Token& keyword = expect(TokenType::Var, "'var'");
    const Token& name = expect(TokenType::Ident, "variable name");
    auto decl = std::make_unique<ast::VarDecl>();
    decl->line = keyword.line;
    decl->name = name.text;
    if (check(TokenType::Ident) || check(TokenType::Mul)) decl->type = parseType();
    if (match(TokenType::Assign)) decl->value = parseExpr();
    if (!decl->type && !decl->value) throw ParseError("variable declaration needs a type or an initializer", name.line);
    return decl;
}

ast::StmtPtr Parser::parseReturn() {
    const Token& keyword = expect(TokenType::Return, "'return'");
    auto stmt = std::make_unique<ast::Return>();
    stmt->line = keyword.line;
    if (!check(TokenType::Semicolon) && !check(TokenType::RBrace) && !check(TokenType::Eof)) stmt->value = parseExpr();
    return stmt;
}

ast::ExprPtr Parser::copyAssignable(const ast::Expr& expr) {
    if (const auto* ident = dynamic_cast<const ast::Ident*>(&expr)) {
        auto copy = std::make_unique<ast::Ident>();
        copy->name = ident->name;
        copy->line = ident->line;
        return copy;
    }
    if (const auto* selector = dynamic_cast<const ast::Selector*>(&expr)) {
        auto copy = std::make_unique<ast::Selector>();
        copy->field = selector->field;
        copy->line = selector->line;
        copy->object = copyAssignable(*selector->object);
        return copy;
    }
    throw ParseError("expression is not assignable", expr.line);
}

ast::StmtPtr Parser::parseCompoundAssign(ast::ExprPtr target, TokenType op) {
    if (!dynamic_cast<ast::Ident*>(target.get()) && !dynamic_cast<ast::Selector*>(target.get())) {
        throw ParseError("left side of compound assignment must be assignable", target->line);
    }
    auto binary = std::make_unique<ast::Binary>();
    binary->op = op;
    binary->line = target->line;
    binary->left = copyAssignable(*target);
    binary->right = parseExpr();
    auto assignment = std::make_unique<ast::Assign>();
    assignment->line = target->line;
    assignment->target = std::move(target);
    assignment->value = std::move(binary);
    return assignment;
}

ast::StmtPtr Parser::parseSimple() {
    auto lhs = parseExpr();
    if (check(TokenType::Inc) || check(TokenType::Dec)) {
        const TokenType token = advance().type;
        auto binary = std::make_unique<ast::Binary>();
        binary->op = token == TokenType::Inc ? TokenType::Add : TokenType::Sub;
        binary->line = lhs->line;
        binary->left = copyAssignable(*lhs);
        auto one = std::make_unique<ast::IntLit>();
        one->value = 1;
        one->line = lhs->line;
        binary->right = std::move(one);
        auto assignment = std::make_unique<ast::Assign>();
        assignment->line = lhs->line;
        assignment->target = std::move(lhs);
        assignment->value = std::move(binary);
        return assignment;
    }
    const std::pair<TokenType, TokenType> ops[] = {
        {TokenType::AddAssign, TokenType::Add}, {TokenType::SubAssign, TokenType::Sub}, {TokenType::MulAssign, TokenType::Mul}, {TokenType::QuoAssign, TokenType::Quo}, {TokenType::RemAssign, TokenType::Rem}, {TokenType::AndAssign, TokenType::And}, {TokenType::AndNotAssign, TokenType::AndNot}, {TokenType::OrAssign, TokenType::Or}, {TokenType::XorAssign, TokenType::Xor}, {TokenType::ShlAssign, TokenType::Shl}, {TokenType::ShrAssign, TokenType::Shr}};
    for (const auto& [compound, binary] : ops) {
        if (match(compound)) return parseCompoundAssign(std::move(lhs), binary);
    }
    if (match(TokenType::Define)) {
        auto* ident = dynamic_cast<ast::Ident*>(lhs.get());
        if (!ident) throw ParseError("left side of ':=' must be an identifier", lhs->line);
        auto stmt = std::make_unique<ast::Define>();
        stmt->line = lhs->line;
        stmt->name = ident->name;
        stmt->value = parseExpr();
        return stmt;
    }
    if (match(TokenType::Assign)) {
        if (!dynamic_cast<ast::Ident*>(lhs.get()) && !dynamic_cast<ast::Selector*>(lhs.get()))
            throw ParseError("left side of '=' must be assignable", lhs->line);
        auto stmt = std::make_unique<ast::Assign>();
        stmt->line = lhs->line;
        stmt->target = std::move(lhs);
        stmt->value = parseExpr();
        return stmt;
    }
    auto stmt = std::make_unique<ast::ExprStmt>();
    stmt->line = lhs->line;
    stmt->expr = std::move(lhs);
    return stmt;
}

ast::ExprPtr Parser::parseExpr() { return parseOr(); }

ast::ExprPtr Parser::parseOr() {
    auto expr = parseAnd();
    while (match(TokenType::LOr)) {
        auto node = std::make_unique<ast::Binary>();
        node->op = TokenType::LOr;
        node->line = expr->line;
        node->left = std::move(expr);
        node->right = parseAnd();
        expr = std::move(node);
    }
    return expr;
}

ast::ExprPtr Parser::parseAnd() {
    auto expr = parseCmp();
    while (match(TokenType::LAnd)) {
        auto node = std::make_unique<ast::Binary>();
        node->op = TokenType::LAnd;
        node->line = expr->line;
        node->left = std::move(expr);
        node->right = parseCmp();
        expr = std::move(node);
    }
    return expr;
}

ast::ExprPtr Parser::parseCmp() {
    auto expr = parseAdd();
    while (check(TokenType::Eql) || check(TokenType::Neq) || check(TokenType::Lss) ||
           check(TokenType::Gtr) || check(TokenType::Leq) || check(TokenType::Geq)) {
        const TokenType op = advance().type;
        auto node = std::make_unique<ast::Binary>();
        node->op = op;
        node->line = expr->line;
        node->left = std::move(expr);
        node->right = parseAdd();
        expr = std::move(node);
    }
    return expr;
}

ast::ExprPtr Parser::parseAdd() {
    auto expr = parseMul();
    while (check(TokenType::Add) || check(TokenType::Sub) || check(TokenType::Or) ||
           check(TokenType::Xor)) {
        const TokenType op = advance().type;
        auto node = std::make_unique<ast::Binary>();
        node->op = op;
        node->line = expr->line;
        node->left = std::move(expr);
        node->right = parseMul();
        expr = std::move(node);
    }
    return expr;
}

ast::ExprPtr Parser::parseMul() {
    auto expr = parseUnary();
    while (check(TokenType::Mul) || check(TokenType::Quo) || check(TokenType::Rem) ||
           check(TokenType::And) || check(TokenType::AndNot) || check(TokenType::Shl) ||
           check(TokenType::Shr)) {
        const TokenType op = advance().type;
        auto node = std::make_unique<ast::Binary>();
        node->op = op;
        node->line = expr->line;
        node->left = std::move(expr);
        node->right = parseUnary();
        expr = std::move(node);
    }
    return expr;
}

ast::ExprPtr Parser::parseUnary() {
    if (check(TokenType::And)) {
        const Token& ampersand = advance();
        const Token& typeName = expect(TokenType::Ident, "composite literal type after '&'");
        auto type = std::make_unique<ast::NamedType>();
        type->name = typeName.text;
        type->line = ampersand.line;
        return parseCompositeLiteral(std::move(type), true);
    }
    if (check(TokenType::Sub) || check(TokenType::Not) || check(TokenType::Xor)) {
        const Token& op = advance();
        auto node = std::make_unique<ast::Unary>();
        node->op = op.type;
        node->line = op.line;
        node->operand = parseUnary();
        return node;
    }
    return parsePostfix();
}

ast::ExprPtr Parser::parsePostfix() {
    auto expr = parsePrimary();
    for (;;) {
        if (allowSelector && match(TokenType::Period)) {
            const Token& field = expect(TokenType::Ident, "selector field");
            auto node = std::make_unique<ast::Selector>();
            node->line = field.line;
            node->field = field.text;
            node->object = std::move(expr);
            expr = std::move(node);
            continue;
        }
        if (match(TokenType::LParen)) {
            auto call = std::make_unique<ast::Call>();
            call->line = expr->line;
            call->callee = std::move(expr);
            if (!check(TokenType::RParen)) {
                do {
                    call->args.push_back(parseExpr());
                } while (match(TokenType::Comma));
            }
            expect(TokenType::RParen, "')' after call arguments");
            expr = std::move(call);
            continue;
        }
        if (allowCompositeLiterals && check(TokenType::LBrace) && dynamic_cast<ast::Ident*>(expr.get())) {
            auto* ident = static_cast<ast::Ident*>(expr.get());
            auto type = std::make_unique<ast::NamedType>();
            type->name = ident->name;
            type->line = ident->line;
            expr = parseCompositeLiteral(std::move(type), false);
            continue;
        }
        break;
    }
    return expr;
}

ast::ExprPtr Parser::parseCompositeLiteral(ast::TypePtr type, bool addressOf) {
    const Token& open = expect(TokenType::LBrace, "'{'");
    auto node = std::make_unique<ast::CompositeLit>();
    node->line = open.line;
    node->type = std::move(type);
    node->addressOf = addressOf;
    while (!check(TokenType::RBrace) && !check(TokenType::Eof)) {
        node->elements.push_back(parseExpr());
        if (!match(TokenType::Comma)) break;
    }
    expect(TokenType::RBrace, "'}' after composite literal");
    return node;
}

ast::ExprPtr Parser::parsePrimary() {
    const Token& token = peek();
    switch (token.type) {
        case TokenType::Illegal:
            throw ParseError("illegal token: '" + token.text + "'", token.line);
        case TokenType::Float: {
            advance();
            try {
                size_t used = 0;
                const double value = std::stod(token.text, &used);
                if (used != token.text.size() || !std::isfinite(value)) throw std::invalid_argument("invalid float");
                auto node = std::make_unique<ast::FloatLit>();
                node->line = token.line;
                node->value = value;
                return node;
            } catch (const std::exception&) {
                throw ParseError("invalid float literal", token.line);
            }
        }
        case TokenType::True:
        case TokenType::False: {
            advance();
            auto node = std::make_unique<ast::BoolLit>();
            node->line = token.line;
            node->value = token.type == TokenType::True;
            return node;
        }
        case TokenType::Int: {
            advance();
            int64_t value = 0;
            const auto [end, error] = std::from_chars(token.text.data(), token.text.data() + token.text.size(), value);
            if (error != std::errc{} || end != token.text.data() + token.text.size()) throw ParseError("invalid integer literal", token.line);
            auto node = std::make_unique<ast::IntLit>();
            node->line = token.line;
            node->value = value;
            return node;
        }
        case TokenType::Nil: {
            advance();
            auto node = std::make_unique<ast::NilLit>();
            node->line = token.line;
            return node;
        }
        case TokenType::Ident: {
            advance();
            auto node = std::make_unique<ast::Ident>();
            node->line = token.line;
            node->name = token.text;
            return node;
        }
        case TokenType::LParen: {
            advance();
            auto expr = parseExpr();
            expect(TokenType::RParen, "')' after expression");
            return expr;
        }
        case TokenType::Char:
        case TokenType::String:
        case TokenType::LBrack:
        case TokenType::RBrack:
        case TokenType::Period:
        case TokenType::Inc:
        case TokenType::Dec:
        case TokenType::Break:
        case TokenType::Continue:
        case TokenType::Const:
            throw ParseError("not supported yet: '" + token.text + "'", token.line);
        default:
            throw ParseError("expected expression", token.line);
    }
}
