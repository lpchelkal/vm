#pragma once

#include <string>
#include <unordered_map>
#include <vector>

enum class TokenType {
    Illegal,
    Eof,
    Comment,

    Ident,
    Int,
    Float,
    Char,
    String,

    Add,
    Sub,
    Mul,
    Quo,
    Rem,
    Inc,
    Dec,

    And,
    Or,
    Xor,
    Shl,
    Shr,
    AndNot,

    AddAssign,
    SubAssign,
    MulAssign,
    QuoAssign,
    RemAssign,

    AndAssign,
    OrAssign,
    XorAssign,
    ShlAssign,
    ShrAssign,
    AndNotAssign,

    LAnd,
    LOr,
    Not,

    Eql,
    Neq,
    Lss,
    Gtr,
    Leq,
    Geq,

    Assign,
    Define,

    LParen,
    RParen,
    LBrack,
    RBrack,
    LBrace,
    RBrace,

    Comma,
    Period,
    Semicolon,
    Colon,

    Break,
    Const,
    Continue,
    Else,
    For,
    Func,
    If,
    Return,
    Var,
    True,
    False,
    Nil,

    Package,
    Type,
    Struct,
    Import,
};

inline const std::unordered_map<std::string, TokenType> KEYWORDS = {
    {"break", TokenType::Break},
    {"const", TokenType::Const},
    {"continue", TokenType::Continue},
    {"else", TokenType::Else},
    {"for", TokenType::For},
    {"func", TokenType::Func},
    {"if", TokenType::If},
    {"return", TokenType::Return},
    {"var", TokenType::Var},
    {"true", TokenType::True},
    {"false", TokenType::False},
    {"nil", TokenType::Nil},
    {"package", TokenType::Package},
    {"type", TokenType::Type},
    {"struct", TokenType::Struct},
    {"import", TokenType::Import},
};

struct Token {
    TokenType type;
    std::string text;

    int line;
};

class Lexer {
    std::string src;
    size_t pos = 0;
    int line = 1;

    bool insertSemi = false;

    char peek() const {
        return pos < src.size() ? src[pos] : '\0';
    }
    char peekNext() const {
        return pos + 1 < src.size() ? src[pos + 1] : '\0';
    }
    char advance() {
        if (pos >= src.size())
            return '\0';
        char c = src[pos++];
        if (c == '\n')
            ++line;
        return c;
    }

    void skipIgnorable();
    Token make(TokenType type, std::string text, int tokLine, bool semi);
    Token scanIdentifier(int tokLine);
    Token scanNumber(int tokLine);
    Token scanQuoted(int tokLine);
    Token scanOperator(int tokLine);

public:
    explicit Lexer(std::string source)
        : src(std::move(source)) {
    }

    Token next();

    std::vector<Token> tokenize();
};
