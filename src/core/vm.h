#pragma once

#include <stdexcept>
#include <string>
#include <vector>

#include "core/program.h"
#include "core/value.h"
#include "gc/gc.h"
#include "heap/heap.h"

constexpr size_t FRAME_SIZE = 256;
constexpr size_t MAX_STACK_SIZE = 1 << 20;
constexpr int64_t HEAP_SIZE = 128 * 1024;

class VMError : public std::runtime_error {
    size_t pc;
    Instruction instr;

public:
    VMError(std::string text_, size_t pc_, Instruction instr_) : std::runtime_error(text_), pc(pc_), instr(instr_) {}

    size_t getPc() const { return pc; }
    Instruction getInstr() const { return instr; }
};

class VM {
    std::vector<Frame> frames;

    std::vector<Value> stack;
    Heap heap;

    bool gcEnabled;
    GarbageCollector gc;

    Program program;
    size_t pc = 0;
    size_t base = 0;
    bool stoped = false;

    Value& reg(int64_t index);
    const Value& constant(int64_t index);

    int64_t ia(const Instruction& i) { return reg(i.a()).asInt(); }
    int64_t ib(const Instruction& i) { return reg(i.b()).asInt(); }
    int64_t ic(const Instruction& i) { return reg(i.c()).asInt(); }

    uint64_t ua(const Instruction& i) { return reg(i.a()).asUint(); }
    uint64_t ub(const Instruction& i) { return reg(i.b()).asUint(); }
    uint64_t uc(const Instruction& i) { return reg(i.c()).asUint(); }

    double fa(const Instruction& i) { return reg(i.a()).asFloat(); }
    double fb(const Instruction& i) { return reg(i.b()).asFloat(); }
    double fc(const Instruction& i) { return reg(i.c()).asFloat(); }

    void setIntA(const Instruction& i, int64_t v) { reg(i.a()) = Value::Int(v); }
    void setUintA(const Instruction& i, uint64_t v) { reg(i.a()) = Value::Uint(v); }
    void setFloatA(const Instruction& i, double v) { reg(i.a()) = Value::Float(v); }

    int64_t divisor(const Instruction& i);
    void jump(const Instruction& i);
    void growStack();
    int64_t shift(const Instruction& i);
    int width(const Instruction& i);

    using Handler = void (*)(VM&, const Instruction&);

    static const std::vector<Handler>& handlers();

public:
    explicit VM(const Program& program, const Verifier::RootMap& roots = {}, bool gcEnabled = false)
        : stack(FRAME_SIZE), heap(HEAP_SIZE), gcEnabled(gcEnabled), gc(heap, stack, frames, roots), program(program) {}

    bool step();
    void run();
};
