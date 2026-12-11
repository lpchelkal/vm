#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "compiler/parser.h"
#include "core/opcodes.h"
#include "core/program.h"

struct Type {
    enum Kind { Void, Int, Bool, Ptr };

    Kind kind = Void;
    std::string name;

    Type(Kind kind = Void, std::string name = "") : kind(kind), name(std::move(name)) {}

    bool operator==(const Type &) const = default;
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

    [[noreturn]] static void fail(int line, const std::string &message) {
        throw std::runtime_error("line " + std::to_string(line) + ": " + message);
    }

    Type resolve(const ast::TypeExpr &t) {
        if (auto *ptr = dynamic_cast<const ast::PointerType *>(&t)) {
            auto *elem = dynamic_cast<const ast::NamedType *>(ptr->elem.get());
            if (!elem || !structs.count(elem->name)) {
                fail(t.line, "pointers are supported only to structs");
            }
            return {Type::Ptr, elem->name};
        }

        auto *named = dynamic_cast<const ast::NamedType *>(&t);
        if (!named) {
            fail(t.line, "type not supported yet");
        }
        if (named->name == "int" || named->name == "int64") {
            return {Type::Int};
        }
        if (named->name == "bool") {
            return {Type::Bool};
        }

        fail(t.line, "unknown type '" + named->name + "'");
    }

    const Field &field(const Type &type, const std::string &name, int line) {
        if (type.kind != Type::Ptr) {
            fail(line, "field access on non-struct value");
        }
        for (const Field &f : structs.at(type.name).fields) {
            if (f.name == name) {
                return f;
            }
        }
        fail(line, "struct '" + type.name + "' has no field '" + name + "'");
    }

    void bind(const std::string &name, int line, Operand var) {
        if (var.type.kind == Type::Void) {
            fail(line, "expression has no value");
        }
        if (vars.count(name)) {
            fail(line, "variable '" + name + "' already declared");
        }
        vars[name] = var;
    }

    void declare(const std::string &name, int line, Operand value) {
        uint8_t rr = top++;
        emit(Instruction::ABC(MV, rr, value.reg));
        bind(name, line, {rr, value.type});
    }

    void genFunc(const ast::Func &f) {
        funcAddr[f.name] = out.code.size();
        vars.clear();
        top = 0;

        const Signature &sig = funcs.at(f.name);
        for (size_t i = 0; i < f.params.size(); i++) {
            vars[f.params[i].name] = {static_cast<uint8_t>(top++), sig.params[i]};
        }

        genBlock(*f.body);
        emit(Instruction::ABC(RET, 0));
    }

    void genBlock(const ast::Block &b) {
        for (const auto &s : b.body) {
            genStmt(*s);
        }
    }

    void genStmt(const ast::Stmt &s) {
        if (auto *e = dynamic_cast<const ast::ExprStmt *>(&s)) {
            genExpr(*e->expr);
            return;
        }
        if (auto *e = dynamic_cast<const ast::Define *>(&s)) {
            declare(e->name, e->line, genExpr(*e->value));
            return;
        }
        if (auto *e = dynamic_cast<const ast::VarDecl *>(&s)) {
            if (e->value) {
                declare(e->name, e->line, genExpr(*e->value));
                return;
            }
            uint8_t rr = top++;
            emit(Instruction::AD(LI, rr, 0));
            bind(e->name, e->line, {rr, resolve(*e->type)});
            return;
        }
        if (auto *e = dynamic_cast<const ast::Assign *>(&s)) {
            if (auto *sel = dynamic_cast<const ast::Selector *>(e->target.get())) {
                Operand obj = genExpr(*sel->object);
                const Field &f = field(obj.type, sel->field, sel->line);
                Operand value = genExpr(*e->value);
                emit(Instruction::ABC(STORE64, obj.reg, value.reg, f.offset));
                return;
            }
            Operand target = genExpr(*e->target);
            Operand value = genExpr(*e->value);
            emit(Instruction::ABC(MV, target.reg, value.reg));
            return;
        }
        if (auto *e = dynamic_cast<const ast::If *>(&s)) {
            Operand c = genExpr(*e->cond);
            if (c.type.kind != Type::Bool) {
                fail(e->line, "condition must be bool");
            }
            uint8_t rc = c.reg;
            size_t jz = emit(Instruction::AD(JZ, rc));

            genBlock(*e->then);

            if (!e->elseBranch) {
                out.code[jz] = Instruction::AD(JZ, rc, static_cast<int32_t>(out.code.size()));
                return;
            }

            size_t jmp = emit(Instruction::AD(JMP));
            out.code[jz] = Instruction::AD(JZ, rc, static_cast<int32_t>(out.code.size()));

            genStmt(*e->elseBranch);
            out.code[jmp] = Instruction::AD(JMP, 0, static_cast<int32_t>(out.code.size()));
            return;
        }
        if (auto *e = dynamic_cast<const ast::For *>(&s)) {
            if (e->init) {
                genStmt(*e->init);
            }

            size_t start = out.code.size();
            uint8_t rc = 0;
            size_t jz = 0;
            if (e->cond) {
                Operand c = genExpr(*e->cond);
                if (c.type.kind != Type::Bool) {
                    fail(e->line, "condition must be bool");
                }
                rc = c.reg;
                jz = emit(Instruction::AD(JZ, rc));
            }

            genBlock(*e->body);
            if (e->step) {
                genStmt(*e->step);
            }
            emit(Instruction::AD(JMP, 0, static_cast<int32_t>(start)));

            if (e->cond) {
                out.code[jz] = Instruction::AD(JZ, rc, static_cast<int32_t>(out.code.size()));
            }
            return;
        }
        if (auto *e = dynamic_cast<const ast::Return *>(&s)) {
            uint8_t r = 0;
            if (e->value) {
                r = genExpr(*e->value).reg;
            }
            emit(Instruction::ABC(RET, r));
            return;
        }
        if (auto *e = dynamic_cast<const ast::Block *>(&s)) {
            genBlock(*e);
            return;
        }

        fail(s.line, "statement not supported yet");
    }

    Operand genExpr(const ast::Expr &e) {
        if (auto *lit = dynamic_cast<const ast::IntLit *>(&e)) {
            uint8_t r = top++;
            if (lit->value >= INT16_MIN && lit->value <= INT16_MAX) {
                emit(Instruction::AD(LI, r, static_cast<int32_t>(lit->value)));
            } else {
                out.constants.push_back({Constant::Type::Int, Value::Int(lit->value)});
                emit(Instruction::AD(LK, r, static_cast<int32_t>(out.constants.size() - 1)));
            }
            return {r, {Type::Int}};
        }
        if (auto *lit = dynamic_cast<const ast::BoolLit *>(&e)) {
            uint8_t r = top++;
            emit(Instruction::AD(LI, r, lit->value ? 1 : 0));
            return {r, {Type::Bool}};
        }
        if (auto *call = dynamic_cast<const ast::Call *>(&e)) {
            return genCall(*call);
        }
        if (auto *ident = dynamic_cast<const ast::Ident *>(&e)) {
            auto it = vars.find(ident->name);
            if (it == vars.end()) {
                fail(ident->line, "unknown variable '" + ident->name + "'");
            }
            return it->second;
        }
        if (auto *lit = dynamic_cast<const ast::CompositeLit *>(&e)) {
            return genComposite(*lit);
        }
        if (auto *sel = dynamic_cast<const ast::Selector *>(&e)) {
            Operand obj = genExpr(*sel->object);
            const Field &f = field(obj.type, sel->field, sel->line);
            uint8_t rr = top++;
            emit(Instruction::ABC(LOAD64, rr, obj.reg, f.offset));
            return {rr, f.type};
        }
        if (auto *un = dynamic_cast<const ast::Unary *>(&e)) {
            return genUnary(*un);
        }
        if (auto *bin = dynamic_cast<const ast::Binary *>(&e)) {
            return genBinary(*bin);
        }

        fail(e.line, "expression not supported yet");
    }

    Operand genComposite(const ast::CompositeLit &lit) {
        auto *named = dynamic_cast<const ast::NamedType *>(lit.type.get());
        if (!named || !structs.count(named->name)) {
            fail(lit.line, "unknown struct type");
        }
        if (!lit.addressOf) {
            fail(lit.line, "struct values not supported yet, use &" + named->name + "{...}");
        }

        const StructInfo &info = structs.at(named->name);
        if (!lit.elements.empty() && lit.elements.size() != info.fields.size()) {
            fail(lit.line, "wrong number of fields in " + named->name + "{...}");
        }

        uint8_t rsize = top++;
        emit(Instruction::AD(LI, rsize, static_cast<int32_t>(info.size)));
        uint8_t rp = top++;
        emit(Instruction::ABC(ALLOC, rp, rsize));

        for (size_t i = 0; i < info.fields.size(); i++) {
            uint8_t rv;
            if (lit.elements.empty()) {
                rv = top++;
                emit(Instruction::AD(LI, rv, 0));
            } else {
                rv = genExpr(*lit.elements[i]).reg;
            }
            emit(Instruction::ABC(STORE64, rp, rv, info.fields[i].offset));
        }

        return {rp, {Type::Ptr, named->name}};
    }

    Operand genCall(const ast::Call &call) {
        auto *name = dynamic_cast<const ast::Ident *>(call.callee.get());
        if (!name) {
            fail(call.line, "call not supported yet");
        }

        if (name->name == "print" || name->name == "println") {
            bool line = name->name == "println";
            uint8_t ns = 0;
            if (line) {
                ns = top++;
                emit(Instruction::AD(LI, ns, ' '));
            }
            for (size_t i = 0; i < call.args.size(); i++) {
                if (line && i > 0) {
                    emit(Instruction::ABC(CPR, ns));
                }
                emit(Instruction::ABC(IPR, genExpr(*call.args[i]).reg));
            }
            if (line) {
                uint8_t nl = top++;
                emit(Instruction::AD(LI, nl, '\n'));
                emit(Instruction::ABC(CPR, nl));
            }
            return {0, {Type::Void}};
        }
        if (name->name == "input") {
            uint8_t r = top++;
            emit(Instruction::ABC(IIN, r));
            return {r, {Type::Int}};
        }

        auto sig = funcs.find(name->name);
        if (sig == funcs.end()) {
            fail(call.line, "unknown function '" + name->name + "'");
        }

        uint8_t base = top;
        top += call.args.size();

        for (size_t i = 0; i < call.args.size(); i++) {
            uint8_t r = genExpr(*call.args[i]).reg;
            emit(Instruction::ABC(MV, base + i, r));
        }

        size_t at = emit(Instruction::AD(CALL, base));
        calls.push_back({at, name->name});

        if (call.args.empty()) {
            top++;
        }
        return {base, sig->second.result};
    }

    Operand genUnary(const ast::Unary &un) {
        uint8_t ro = genExpr(*un.operand).reg;
        uint8_t rr = top++;

        switch (un.op) {
        case TokenType::Sub:
            emit(Instruction::ABC(NEG, rr, ro));
            return {rr, {Type::Int}};
        case TokenType::Not:
            emit(Instruction::ABC(NOT, rr, ro));
            return {rr, {Type::Bool}};
        case TokenType::Xor: {
            uint8_t ones = top++;
            emit(Instruction::AD(LI, ones, -1));
            emit(Instruction::ABC(BXOR, rr, ro, ones));
            return {rr, {Type::Int}};
        }
        default:
            fail(un.line, "operator not supported yet");
        }
    }

    Operand genBinary(const ast::Binary &bin) {
        if (bin.op == TokenType::LAnd || bin.op == TokenType::LOr) {
            Opcode jump = bin.op == TokenType::LAnd ? JZ : JNZ;
            uint8_t rr = top++;

            uint8_t rleft = genExpr(*bin.left).reg;
            emit(Instruction::ABC(MV, rr, rleft));
            size_t skip = emit(Instruction::AD(jump, rr));

            uint8_t rright = genExpr(*bin.right).reg;
            emit(Instruction::ABC(MV, rr, rright));

            out.code[skip] = Instruction::AD(jump, rr, static_cast<int32_t>(out.code.size()));
            return {rr, {Type::Bool}};
        }

        uint8_t rleft = genExpr(*bin.left).reg;
        uint8_t rright = genExpr(*bin.right).reg;
        uint8_t rr = top++;

        switch (bin.op) {
        case TokenType::Add:
            emit(Instruction::ABC(ADD, rr, rleft, rright));
            return {rr, {Type::Int}};
        case TokenType::Sub:
            emit(Instruction::ABC(SUB, rr, rleft, rright));
            return {rr, {Type::Int}};
        case TokenType::Mul:
            emit(Instruction::ABC(MUL, rr, rleft, rright));
            return {rr, {Type::Int}};
        case TokenType::Quo:
            emit(Instruction::ABC(IDIV, rr, rleft, rright));
            return {rr, {Type::Int}};
        case TokenType::Rem:
            emit(Instruction::ABC(IMOD, rr, rleft, rright));
            return {rr, {Type::Int}};

        case TokenType::Eql:
            emit(Instruction::ABC(EQ, rr, rleft, rright));
            return {rr, {Type::Bool}};
        case TokenType::Neq:
            emit(Instruction::ABC(NE, rr, rleft, rright));
            return {rr, {Type::Bool}};
        case TokenType::Lss:
            emit(Instruction::ABC(ILT, rr, rleft, rright));
            return {rr, {Type::Bool}};
        case TokenType::Leq:
            emit(Instruction::ABC(ILE, rr, rleft, rright));
            return {rr, {Type::Bool}};
        case TokenType::Gtr:
            emit(Instruction::ABC(ILT, rr, rright, rleft));
            return {rr, {Type::Bool}};
        case TokenType::Geq:
            emit(Instruction::ABC(ILE, rr, rright, rleft));
            return {rr, {Type::Bool}};

        case TokenType::And:
            emit(Instruction::ABC(BAND, rr, rleft, rright));
            return {rr, {Type::Int}};
        case TokenType::Or:
            emit(Instruction::ABC(BOR, rr, rleft, rright));
            return {rr, {Type::Int}};
        case TokenType::Xor:
            emit(Instruction::ABC(BXOR, rr, rleft, rright));
            return {rr, {Type::Int}};
        case TokenType::Shl:
            emit(Instruction::ABC(SHL, rr, rleft, rright));
            return {rr, {Type::Int}};
        case TokenType::Shr:
            emit(Instruction::ABC(ISHR, rr, rleft, rright));
            return {rr, {Type::Int}};
        case TokenType::AndNot: {
            uint8_t ones = top++;
            emit(Instruction::AD(LI, ones, -1));
            emit(Instruction::ABC(BXOR, rr, rright, ones));
            emit(Instruction::ABC(BAND, rr, rleft, rr));
            return {rr, {Type::Int}};
        }

        default:
            fail(bin.line, "operator not supported yet");
        }
    }

public:
    Program generate(const ast::Module &module) {
        out = {};
        funcAddr.clear();
        funcs.clear();
        structs.clear();
        calls.clear();

        for (const auto &st : module.structs) {
            if (structs.count(st.name)) {
                fail(st.line, "struct '" + st.name + "' already declared");
            }
            structs[st.name] = {};
        }

        for (const auto &st : module.structs) {
            StructInfo &info = structs[st.name];
            for (const auto &f : st.fields) {
                if (info.size + 8 > 256) {
                    fail(f.line, "too many fields in struct '" + st.name + "'");
                }
                info.fields.push_back({f.name, resolve(*f.type), static_cast<uint8_t>(info.size)});
                info.size += 8;
            }
        }

        for (const auto &f : module.funcs) {
            if (funcs.count(f->name)) {
                fail(f->line, "function '" + f->name + "' already declared");
            }
            Signature sig;
            for (const auto &p : f->params) {
                sig.params.push_back(resolve(*p.type));
            }
            if (f->result) {
                sig.result = resolve(*f->result);
            }
            funcs[f->name] = sig;
        }

        size_t callMain = emit(Instruction::AD(CALL));
        emit(Instruction::ABC(STP));

        for (const auto &f : module.funcs) {
            genFunc(*f);
        }

        auto it = funcAddr.find("main");
        if (it == funcAddr.end()) {
            throw std::runtime_error("function 'main' not found");
        }
        out.code[callMain] = Instruction::AD(CALL, 0, static_cast<int32_t>(it->second));

        for (const auto &[at, fname] : calls) {
            out.code[at] = Instruction::AD(CALL, out.code[at].a(), static_cast<int32_t>(funcAddr.at(fname)));
        }

        return out;
    }
};
