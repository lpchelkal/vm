#include "lexer.h"

#include <cctype>

namespace {

bool isDigit(char c) {
    return std::isdigit(static_cast<unsigned char>(c));
}

bool isIdentStart(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
}

bool isIdentCont(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

bool endsStatement(TokenType type) {
    switch (type) {
        case TokenType::Ident:
        case TokenType::Int:
        case TokenType::Float:
        case TokenType::Char:
        case TokenType::String:
        case TokenType::Break:
        case TokenType::Continue:
        case TokenType::Return:
        case TokenType::True:
        case TokenType::False:
        case TokenType::Nil:
        case TokenType::Inc:
        case TokenType::Dec:
        case TokenType::RParen:
        case TokenType::RBrack:
        case TokenType::RBrace:
            return true;
        default:
            return false;
    }
}

}  // namespace

Token Lexer::make(TokenType type, std::string text, int tokLine, bool semi) {
    insertSemi = semi;
    return Token{type, std::move(text), tokLine};
}

void Lexer::skipIgnorable() {
    for (;;) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\r' || (c == '\n' && !insertSemi)) {
            advance();
            continue;
        }
        if (c == '/' && peekNext() == '/') {
            advance();
            advance();
            while (peek() != '\0' && peek() != '\n')
                advance();
            continue;
        }
        return;
    }
}

Token Lexer::scanIdentifier(int tokLine) {
    std::string text;
    text.push_back(advance());
    while (isIdentCont(peek()))
        text.push_back(advance());

    if (auto it = KEYWORDS.find(text); it != KEYWORDS.end())
        return make(it->second, std::move(text), tokLine, endsStatement(it->second));
    return make(TokenType::Ident, std::move(text), tokLine, true);
}

Token Lexer::scanNumber(int tokLine) {
    std::string text;
    bool floating = false;

    if (peek() == '.') {
        floating = true;
        text.push_back(advance());
    } else {
        while (isDigit(peek()))
            text.push_back(advance());
        if (peek() == '.' && peekNext() != '.') {
            floating = true;
            text.push_back(advance());
        }
    }
    while (isDigit(peek()))
        text.push_back(advance());

    if (peek() == 'e' || peek() == 'E') {
        size_t savedPos = pos;
        int savedLine = line;
        std::string exp(1, advance());
        if (peek() == '+' || peek() == '-')
            exp.push_back(advance());
        if (isDigit(peek())) {
            floating = true;
            while (isDigit(peek()))
                exp.push_back(advance());
            text += exp;
        } else {
            pos = savedPos;
            line = savedLine;
        }
    }

    return make(floating ? TokenType::Float : TokenType::Int, std::move(text), tokLine,
                true);
}

Token Lexer::scanQuoted(int tokLine) {
    const char quote = advance();
    std::string text;
    while (true) {
        char c = peek();
        if (c == '\0' || c == '\n')
            break;
        advance();
        if (c == quote)
            break;
        text.push_back(c);
        if (c == '\\' && peek() != '\0' && peek() != '\n')
            text.push_back(advance());
    }
    TokenType type = quote == '"' ? TokenType::String : TokenType::Char;
    return make(type, std::move(text), tokLine, true);
}

Token Lexer::scanOperator(int tokLine) {
    char c = advance();
    auto two = [&](char second, TokenType one, TokenType both, bool semiOne, bool semiBoth) {
        if (peek() == second) {
            advance();
            return make(both, std::string{c, second}, tokLine, semiBoth);
        }
        return make(one, std::string(1, c), tokLine, semiOne);
    };

    switch (c) {
        case '+':
            if (peek() == '+') {
                advance();
                return make(TokenType::Inc, "++", tokLine, true);
            }
            if (peek() == '=') {
                advance();
                return make(TokenType::AddAssign, "+=", tokLine, false);
            }
            return make(TokenType::Add, "+", tokLine, false);
        case '-':
            if (peek() == '-') {
                advance();
                return make(TokenType::Dec, "--", tokLine, true);
            }
            if (peek() == '=') {
                advance();
                return make(TokenType::SubAssign, "-=", tokLine, false);
            }
            return make(TokenType::Sub, "-", tokLine, false);
        case '*':
            if (peek() == '=') {
                advance();
                return make(TokenType::MulAssign, "*=", tokLine, false);
            }
            return make(TokenType::Mul, "*", tokLine, false);
        case '/':
            if (peek() == '=') {
                advance();
                return make(TokenType::QuoAssign, "/=", tokLine, false);
            }
            return make(TokenType::Quo, "/", tokLine, false);
        case '%':
            if (peek() == '=') {
                advance();
                return make(TokenType::RemAssign, "%=", tokLine, false);
            }
            return make(TokenType::Rem, "%", tokLine, false);
        case '&':
            if (peek() == '&') {
                advance();
                return make(TokenType::LAnd, "&&", tokLine, false);
            }
            if (peek() == '^' && peekNext() == '=') {
                advance();
                advance();
                return make(TokenType::AndNotAssign, "&^=", tokLine, false);
            }
            if (peek() == '^') {
                advance();
                return make(TokenType::AndNot, "&^", tokLine, false);
            }
            if (peek() == '=') {
                advance();
                return make(TokenType::AndAssign, "&=", tokLine, false);
            }
            return make(TokenType::And, "&", tokLine, false);
        case '|':
            if (peek() == '|') {
                advance();
                return make(TokenType::LOr, "||", tokLine, false);
            }
            if (peek() == '=') {
                advance();
                return make(TokenType::OrAssign, "|=", tokLine, false);
            }
            return make(TokenType::Or, "|", tokLine, false);
        case '^':
            if (peek() == '=') {
                advance();
                return make(TokenType::XorAssign, "^=", tokLine, false);
            }
            return make(TokenType::Xor, "^", tokLine, false);
        case '!':
            return two('=', TokenType::Not, TokenType::Neq, false, false);
        case '=':
            return two('=', TokenType::Assign, TokenType::Eql, false, false);
        case '<':
            if (peek() == '<' && peekNext() == '=') {
                advance();
                advance();
                return make(TokenType::ShlAssign, "<<=", tokLine, false);
            }
            if (peek() == '<') {
                advance();
                return make(TokenType::Shl, "<<", tokLine, false);
            }
            return two('=', TokenType::Lss, TokenType::Leq, false, false);
        case '>':
            if (peek() == '>' && peekNext() == '=') {
                advance();
                advance();
                return make(TokenType::ShrAssign, ">>=", tokLine, false);
            }
            if (peek() == '>') {
                advance();
                return make(TokenType::Shr, ">>", tokLine, false);
            }
            return two('=', TokenType::Gtr, TokenType::Geq, false, false);
        case ':':
            return two('=', TokenType::Colon, TokenType::Define, false, false);
        case '(':
            return make(TokenType::LParen, "(", tokLine, false);
        case ')':
            return make(TokenType::RParen, ")", tokLine, true);
        case '[':
            return make(TokenType::LBrack, "[", tokLine, false);
        case ']':
            return make(TokenType::RBrack, "]", tokLine, true);
        case '{':
            return make(TokenType::LBrace, "{", tokLine, false);
        case '}':
            return make(TokenType::RBrace, "}", tokLine, true);
        case ',':
            return make(TokenType::Comma, ",", tokLine, false);
        case '.':
            return make(TokenType::Period, ".", tokLine, false);
        case ';':
            return make(TokenType::Semicolon, ";", tokLine, false);
        default:
            return make(TokenType::Illegal, std::string(1, c), tokLine, insertSemi);
    }
}

Token Lexer::next() {
    skipIgnorable();

    const int tokLine = line;
    const char c = peek();

    if (insertSemi && (c == '\n' || c == '\0')) {
        if (c == '\n')
            advance();
        return make(TokenType::Semicolon, "\n", tokLine, false);
    }
    if (c == '\0')
        return make(TokenType::Eof, "", line, false);

    if (isIdentStart(c))
        return scanIdentifier(tokLine);
    if (isDigit(c) || (c == '.' && isDigit(peekNext())))
        return scanNumber(tokLine);
    if (c == '"' || c == '\'')
        return scanQuoted(tokLine);
    return scanOperator(tokLine);
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> res;
    do {
        res.push_back(next());
    } while (res.back().type != TokenType::Eof);
    return res;
}
