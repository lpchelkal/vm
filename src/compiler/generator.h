#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "compiler/parser.h"
#include "core/program.h"

struct Type {
    enum Kind { Void,
                Int,
                Bool,
                Ptr };

    Kind kind = Void;
    std::string name;

    Type(Kind kind = Void, std::string name = "") : kind(kind), name(std::move(name)) {}

    bool operator==(const Type&) const = default;
};

struct Operand {
    uint8_t reg = 0;
    Type type;
};

struct Field {
    std::string name;
    Type type;
    uint8_t offset = 0;
};

struct StructInfo {
    std::vector<Field> fields;
    size_t size = 0;
};

struct Signature {
    std::vector<Type> params;
    Type result;
};

class Generator {
    Program out;
    std::unordered_map<std::string, size_t> funcAddr;
    std::unordered_map<std::string, Signature> funcs;
    std::unordered_map<std::string, StructInfo> structs;
    std::unordered_map<std::string, Operand> vars;
    std::vector<std::pair<size_t, std::string>> calls;
    size_t top = 0;

    size_t emit(Instruction ins) {
        out.code.push_back(ins);
        return out.code.size() - 1;
    }

    [[noreturn]] static void fail(int line, const std::string& message) {
        throw std::runtime_error("line " + std::to_string(line) + ": " + message);
    }

    Type resolve(const ast::TypeExpr& t);
    const Field& field(const Type& type, const std::string& name, int line);

    void bind(const std::string& name, int line, Operand var);
    void declare(const std::string& name, int line, Operand value);

    void genFunc(const ast::Func& f);
    void genBlock(const ast::Block& b);
    void genStmt(const ast::Stmt& s);

    Operand genExpr(const ast::Expr& e);
    Operand genComposite(const ast::CompositeLit& lit);
    Operand genCall(const ast::Call& call);

    Operand genUnary(const ast::Unary& un);
    Operand genBinary(const ast::Binary& bin);

public:
    Program generate(const ast::Module& module);
};
