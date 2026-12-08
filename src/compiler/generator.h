#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>
#include <unordered_map>

#include "compiler/parser.h"
#include "core/opcodes.h"
#include "core/program.h"


class Generator {
    Program out;
    std::unordered_map<std::string, size_t> funcAddr;
    std::unordered_map<std::string, uint8_t> vars;
    std::vector<std::pair<size_t, std::string>> calls;
    size_t top = 0;

    size_t emit(Instruction ins) {
        out.code.push_back(ins);
        return out.code.size() - 1;
    }

    void genFunc(const ast::Func &f) {
        funcAddr[f.name] = out.code.size();
        vars.clear();
        top = 0;

        for (size_t i = 0; i < f.params.size(); i += 1) {
            vars[f.params[i].name] = top ++;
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
            uint8_t rv = genExpr(*e->value);
            uint8_t rr = top++;

            emit(Instruction::ABC(MV, rr, rv));

            if (vars.count(e->name)) {
                throw std::runtime_error("line " + std::to_string(e->line) + ": variable '" + e->name + "' already declared");
            }

            vars[e->name] = rr;

            return;
        }
        if (auto *e = dynamic_cast<const ast::VarDecl *>(&s)) {
            if (vars.count(e->name)) {
                throw std::runtime_error("line " + std::to_string(e->line) + ": variable '" + e->name + "' already declared");
            }

            uint8_t rr;
            if (e->value) {
                uint8_t rv = genExpr(*e->value);
                rr = top++;
                emit(Instruction::ABC(MV, rr, rv));
            } else {
                rr = top++;
                emit(Instruction::AD(LI, rr, 0));
            }

            vars[e->name] = rr;
            return;
        }
        if (auto *e = dynamic_cast<const ast::Assign *>(&s)) {
            uint8_t rt = genExpr(*e->target);
            uint8_t rv = genExpr(*e->value);

            emit(Instruction::ABC(MV, rt, rv));

            return;
        }
        if (auto *e = dynamic_cast<const ast::If *>(&s)) {
            uint8_t rc = genExpr(*e->cond);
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
                rc = genExpr(*e->cond);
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
                r = genExpr(*e->value);
            }
            emit(Instruction::ABC(RET, r));
            return;
        }

        if (auto *e = dynamic_cast<const ast::Block *>(&s)) {
            genBlock(*e);
            return;
        }

        throw std::runtime_error("statement not supported yet");
    }

    uint8_t genExpr(const ast::Expr &e) {
        if (auto *lit = dynamic_cast<const ast::IntLit *>(&e)) {
            uint8_t r = top++;
            if (lit->value >= INT16_MIN && lit->value <= INT16_MAX) {
                emit(Instruction::AD(LI, r, static_cast<int32_t>(lit->value)));
            } else {
                out.constants.push_back({Constant::Type::Int, Value::Int(lit->value)});
                emit(Instruction::AD(LK, r, static_cast<int32_t>(out.constants.size() - 1)));
            }
            return r;
        }
        if (auto *lit = dynamic_cast<const ast::BoolLit *>(&e)) {
            uint8_t r = top++;
            emit(Instruction::AD(LI, r, lit->value ? 1 : 0));
            return r;
        }
        if (auto *call = dynamic_cast<const ast::Call *>(&e)) {
            auto *name = dynamic_cast<const ast::Ident *>(call->callee.get());
            if (name) {
                if (name->name == "print") {
                    uint8_t r = 0;
                    for (const auto &arg : call->args) {
                        r = genExpr(*arg);
                        emit(Instruction::ABC(IPR, r));
                    }
                    return r;
                } else if (name->name == "println") {
                    uint8_t r = 0;
                    uint8_t nl = top++;
                    uint8_t ns = top++;

                    emit(Instruction::AD(LI, nl, '\n'));
                    emit(Instruction::AD(LI, ns, ' '));

                    for (size_t i = 0; i < call->args.size(); i++) {
                        if (i > 0) {
                            emit(Instruction::ABC(CPR, ns));
                        }
                        r = genExpr(*call->args[i]);
                        emit(Instruction::ABC(IPR, r));
                    }

                    emit(Instruction::ABC(CPR, nl));
                    return r;
                } else if (name->name == "input") {
                    uint8_t r = top++;
                    emit(Instruction::ABC(IIN, r));
                    return r;
                }

                uint8_t base = top;
                top += call->args.size();

                for (size_t i = 0; i < call->args.size(); i++) {
                    uint8_t r = genExpr(*call->args[i]);
                    emit(Instruction::ABC(MV, base + i, r));
                }

                size_t at = emit(Instruction::AD(CALL, base));
                calls.push_back({at, name->name});

                if (call->args.empty()) {
                    top++;
                }
                return base;
            }
        }
        if (auto *ident = dynamic_cast<const ast::Ident *>(&e)) {
            auto it = vars.find(ident->name);
            if (it == vars.end()) {
                throw std::runtime_error("line " + std::to_string(ident->line) +  ": unknown variable '" + ident->name + "'");
            }
            return it->second;
        }
        if (auto *un = dynamic_cast<const ast::Unary *>(&e)) {
            uint8_t ro = genExpr(*un->operand);

            uint8_t rr = top++;

            switch (un->op) {
            case TokenType::Sub:
                emit(Instruction::ABC(NEG, rr, ro));
                break;
            case TokenType::Not:
                emit(Instruction::ABC(NOT, rr, ro));
                break;
            case TokenType::Xor: {
                uint8_t ones = top++;
                emit(Instruction::AD(LI, ones, -1));
                emit(Instruction::ABC(BXOR, rr, ro, ones));
                break;
            }
            default:
                throw std::runtime_error("line " + std::to_string(un->line) + ": operator not supported yet");
            }

            return rr;
        }


        if (auto *bin = dynamic_cast<const ast::Binary *>(&e)) {
            if (bin->op == TokenType::LAnd || bin->op == TokenType::LOr) {
                Opcode jump = bin->op == TokenType::LAnd ? JZ : JNZ;
                uint8_t rr = top++;

                uint8_t rleft = genExpr(*bin->left);
                emit(Instruction::ABC(MV, rr, rleft));
                size_t skip = emit(Instruction::AD(jump, rr));

                uint8_t rright = genExpr(*bin->right);
                emit(Instruction::ABC(MV, rr, rright));

                out.code[skip] = Instruction::AD(jump, rr, static_cast<int32_t>(out.code.size()));
                return rr;
            }

            uint8_t rleft = genExpr(*bin->left);
            uint8_t rright = genExpr(*bin->right);

            uint8_t rr = top++;

            switch (bin->op) {
            case TokenType::Add:
                emit(Instruction::ABC(ADD, rr, rleft, rright));
                break;
            case TokenType::Sub:
                emit(Instruction::ABC(SUB, rr, rleft, rright));
                break;
            case TokenType::Mul:
                emit(Instruction::ABC(MUL, rr, rleft, rright));
                break;
            case TokenType::Quo:
                emit(Instruction::ABC(IDIV, rr, rleft, rright));
                break;
            case TokenType::Rem:
                emit(Instruction::ABC(IMOD, rr, rleft, rright));
                break;
            case TokenType::Eql:
                emit(Instruction::ABC(EQ, rr, rleft, rright));
                break;
            case TokenType::Neq:
                emit(Instruction::ABC(NE, rr, rleft, rright));
                break;
            case TokenType::Lss:
                emit(Instruction::ABC(ILT, rr, rleft, rright));
                break;
            case TokenType::Leq:
                emit(Instruction::ABC(ILE, rr, rleft, rright));
                break;
            case TokenType::Gtr:
                emit(Instruction::ABC(ILT, rr, rright, rleft));
                break;
            case TokenType::Geq:
                emit(Instruction::ABC(ILE, rr, rright, rleft));
                break;

            case TokenType::And:
                emit(Instruction::ABC(BAND, rr, rleft, rright));
                break;
            case TokenType::Or:
                emit(Instruction::ABC(BOR, rr, rleft, rright));
                break;
            case TokenType::Xor:
                emit(Instruction::ABC(BXOR, rr, rleft, rright));
                break;
            case TokenType::Shl:
                emit(Instruction::ABC(SHL, rr, rleft, rright));
                break;
            case TokenType::Shr:
                emit(Instruction::ABC(ISHR, rr, rleft, rright));
                break;
            case TokenType::AndNot: {
                uint8_t ones = top++;
                emit(Instruction::AD(LI, ones, -1));
                emit(Instruction::ABC(BXOR, rr, rright, ones));
                emit(Instruction::ABC(BAND, rr, rleft, rr));
                break;
            }

            default:
                throw std::runtime_error("line " + std::to_string(bin->line) + ": operator not supported yet");
            }

            return rr;
        }

        throw std::runtime_error("expression not supported yet");
    }

public:
    Program generate(const ast::Module &module) {
        out = {};
        funcAddr.clear();
        calls.clear();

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
            auto f = funcAddr.find(fname);
            if (f == funcAddr.end()) {
                throw std::runtime_error("unknown function '" + fname + "'");
            }
            out.code[at] = Instruction::AD(CALL, out.code[at].a(), static_cast<int32_t>(f->second));
        }

        return out;
    }
};
