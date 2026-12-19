#include "core/vm.h"

#include <iostream>

#include "core/opcodes.h"
#include "core/value.h"


Value& VM::reg(int64_t index) {
    if (index < 0 || base + index >= stack.size()) {
        throw VMError("reg: index out of range", pc - 1, program.code[pc - 1]);
    }
    return stack[base + index];
}

const Value& VM::constant(int64_t index) {
    if (index < 0 || index >= static_cast<int64_t>(program.constants.size())) {
        throw VMError("constant: index out of range", pc - 1, program.code[pc - 1]);
    }
    return program.constants[index].value;
}

int64_t VM::divisor(const Instruction& i) {
    int64_t c = ic(i);
    if (c == 0)
        throw VMError("division by zero", pc - 1, i);
    if (c == -1 && ib(i) == INT64_MIN)
        throw VMError("integer overflow", pc - 1, i);
    return c;
}

void VM::jump(const Instruction& i) {
    if (i.d() >= program.code.size())
        throw VMError("jump out of program", pc - 1, i);
    pc = i.d();
}

void VM::growStack() {
    size_t need = base + FRAME_SIZE;
    if (need > MAX_STACK_SIZE) {
        throw VMError("stack overflow", pc - 1, program.code[pc - 1]);
    }

    if (need > stack.size()) {
        stack.resize(stack.size() * 2);
    }
}

int64_t VM::shift(const Instruction& i) {
    int64_t s = ic(i);
    if (s < 0) {
        throw VMError("negative shift", pc - 1, i);
    }
    return s;
}

int VM::width(const Instruction& i) {
    int c = i.c();
    if (c != 8 && c != 16 && c != 32) {
        throw VMError("extension width must be 8, 16 or 32", pc - 1, i);
    }
    return c;
}

const std::vector<VM::Handler>& VM::handlers() {
    static const std::vector<Handler> t = [] {
        using I = const Instruction&;
        std::vector<Handler> t(OPCODE_COUNT, nullptr);

        t[STP] = [](VM& v, I) { v.stoped = true; };
        t[MV] = [](VM& v, I i) { v.reg(i.a()) = v.reg(i.b()); };
        t[LI] = [](VM& v, I i) { v.setIntA(i, i.sd()); };
        t[LF] = [](VM& v, I i) { v.setFloatA(i, i.sd()); };
        t[LK] = [](VM& v, I i) { v.reg(i.a()) = v.constant(i.d()); };

        t[JMP] = [](VM& v, I i) { v.jump(i); };
        t[JZ] = [](VM& v, I i) {
            if (v.ia(i) == 0) {
                v.jump(i);
            }
        };
        t[JNZ] = [](VM& v, I i) {
            if (v.ia(i) != 0) {
                v.jump(i);
            }
        };

        t[ADD] = [](VM& v, I i) { v.setUintA(i, v.ub(i) + v.uc(i)); };
        t[SUB] = [](VM& v, I i) { v.setUintA(i, v.ub(i) - v.uc(i)); };
        t[MUL] = [](VM& v, I i) { v.setUintA(i, v.ub(i) * v.uc(i)); };
        t[NEG] = [](VM& v, I i) { v.setUintA(i, 0 - v.ub(i)); };
        t[IDIV] = [](VM& v, I i) {
            int64_t c = v.divisor(i);
            v.setIntA(i, v.ib(i) / c);
        };
        t[IMOD] = [](VM& v, I i) {
            int64_t c = v.divisor(i);
            v.setIntA(i, v.ib(i) % c);
        };
        t[UDIV] = [](VM& v, I i) {
            uint64_t c = v.uc(i);
            if (c == 0) {
                throw VMError("division by zero", v.pc - 1, i);
            }
            v.setUintA(i, v.ub(i) / c);
        };
        t[UMOD] = [](VM& v, I i) {
            uint64_t c = v.uc(i);
            if (c == 0) {
                throw VMError("division by zero", v.pc - 1, i);
            }
            v.setUintA(i, v.ub(i) % c);
        };

        t[FADD] = [](VM& v, I i) { v.setFloatA(i, v.fb(i) + v.fc(i)); };
        t[FSUB] = [](VM& v, I i) { v.setFloatA(i, v.fb(i) - v.fc(i)); };
        t[FMUL] = [](VM& v, I i) { v.setFloatA(i, v.fb(i) * v.fc(i)); };
        t[FDIV] = [](VM& v, I i) { v.setFloatA(i, v.fb(i) / v.fc(i)); };
        t[FNEG] = [](VM& v, I i) { v.setFloatA(i, -v.fb(i)); };

        t[I2F] = [](VM& v, I i) { v.setFloatA(i, static_cast<double>(v.ib(i))); };
        t[F2I] = [](VM& v, I i) {
            double x = v.fb(i);
            int64_t r;
            if (x != x) /* NaN */ {
                r = 0;
            } else if (x >= 0x1p63) {
                r = INT64_MAX;
            } else if (x < -0x1p63) {
                r = INT64_MIN;
            } else {
                r = static_cast<int64_t>(x);
            }
            v.setIntA(i, r);
        };

        t[U2F] = [](VM& v, I i) { v.setFloatA(i, static_cast<double>(v.ub(i))); };
        t[F2U] = [](VM& v, I i) {
            double x = v.fb(i);
            uint64_t r;
            if (x != x /* NaN */ || x <= 0.0) {
                r = 0;
            } else if (x >= 0x1p64) {
                r = UINT64_MAX;
            } else {
                r = static_cast<uint64_t>(x);
            }
            v.setUintA(i, r);
        };

        t[EQ] = [](VM& v, I i) { v.setIntA(i, v.ib(i) == v.ic(i)); };
        t[NE] = [](VM& v, I i) { v.setIntA(i, v.ib(i) != v.ic(i)); };
        t[ILT] = [](VM& v, I i) { v.setIntA(i, v.ib(i) < v.ic(i)); };
        t[ILE] = [](VM& v, I i) { v.setIntA(i, v.ib(i) <= v.ic(i)); };
        t[ULT] = [](VM& v, I i) { v.setIntA(i, v.ub(i) < v.uc(i)); };
        t[ULE] = [](VM& v, I i) { v.setIntA(i, v.ub(i) <= v.uc(i)); };

        t[FEQ] = [](VM& v, I i) { v.setIntA(i, v.fb(i) == v.fc(i)); };
        t[FNE] = [](VM& v, I i) { v.setIntA(i, v.fb(i) != v.fc(i)); };
        t[FLT] = [](VM& v, I i) { v.setIntA(i, v.fb(i) < v.fc(i)); };
        t[FLE] = [](VM& v, I i) { v.setIntA(i, v.fb(i) <= v.fc(i)); };

        t[IIN] = [](VM& v, I i) {
            int64_t x;
            if (!(std::cin >> x))
                throw VMError("IIN: expected an integer", v.pc - 1, i);
            v.setIntA(i, x);
        };
        t[UIN] = [](VM& v, I i) {
            uint64_t x;
            std::cin >> std::ws;
            if (std::cin.peek() == '-' || !(std::cin >> x))
                throw VMError("UIN: expected an unsigned integer", v.pc - 1, i);
            v.setUintA(i, x);
        };
        t[FIN] = [](VM& v, I i) {
            double x;
            if (!(std::cin >> x))
                throw VMError("FIN: expected a number", v.pc - 1, i);
            v.setFloatA(i, x);
        };
        t[CIN] = [](VM& v, I i) { v.setIntA(i, std::cin.get()); };

        t[IPR] = [](VM& v, I i) { std::cout << v.ia(i); };
        t[UPR] = [](VM& v, I i) { std::cout << v.ua(i); };
        t[FPR] = [](VM& v, I i) { std::cout << v.fa(i); };
        t[CPR] = [](VM& v, I i) { std::cout << static_cast<char>(v.ia(i)); };

        t[NOT] = [](VM& v, I i) { v.setIntA(i, v.ib(i) == 0); };
        t[BAND] = [](VM& v, I i) { v.setIntA(i, v.ib(i) & v.ic(i)); };
        t[BOR] = [](VM& v, I i) { v.setIntA(i, v.ib(i) | v.ic(i)); };
        t[BXOR] = [](VM& v, I i) { v.setIntA(i, v.ib(i) ^ v.ic(i)); };
        t[SHL] = [](VM& v, I i) {
            int64_t s = v.shift(i);
            v.setUintA(i, s >= 64 ? 0 : v.ub(i) << s);
        };
        t[ISHR] = [](VM& v, I i) {
            int64_t s = v.shift(i);
            v.setIntA(i, s >= 64 ? (v.ib(i) < 0 ? -1 : 0) : v.ib(i) >> s);
        };
        t[USHR] = [](VM& v, I i) {
            int64_t s = v.shift(i);
            v.setUintA(i, s >= 64 ? 0 : v.ub(i) >> s);
        };

        t[IEXT] = [](VM& v, I i) {
            int s = 64 - v.width(i);
            v.setIntA(i, static_cast<int64_t>(static_cast<uint64_t>(v.ib(i)) << s) >> s);
        };
        t[UEXT] = [](VM& v, I i) { v.setUintA(i, v.ub(i) & ((1ULL << v.width(i)) - 1)); };
        t[F32] = [](VM& v, I i) {
            v.setFloatA(i, static_cast<double>(static_cast<float>(v.fb(i))));
        };

        t[CALL] = [](VM& v, I i) {
            v.frames.push_back(Frame{v.pc, v.base});
            v.base += i.a();
            v.growStack();
            v.jump(i);
        };

        t[RET] = [](VM& v, I i) {
            if (v.frames.empty()) {
                v.stoped = true;
                return;
            }

            Frame f = v.frames.back();
            v.frames.pop_back();
            v.reg(0) = v.reg(i.a());

            v.base = f.returnBase;
            v.pc = f.returnPs;
        };

        t[ALLOC] = [](VM& v, I i) {
            uint64_t addr;
            try {
                addr = v.heap.alloc(v.ub(i));
            } catch (const HeapError&) {
                if (!v.gcEnabled) {
                    throw;
                }
                v.gc.collect(v.pc - 1, v.base);
                addr = v.heap.alloc(v.ub(i));
            }
            v.setUintA(i, addr);
        };

        t[FREE] = [](VM& v, I i) {
            v.heap.free(v.ia(i));
        };

        t[LOAD8]   = [](VM& v, I i) { v.setUintA(i, v.heap.read(v.ub(i) + i.c(), 1)); };
        t[STORE8]  = [](VM& v, I i) { v.heap.write(v.ua(i) + i.c(), v.ub(i), 1); };
        t[LOAD16]  = [](VM& v, I i) { v.setUintA(i, v.heap.read(v.ub(i) + i.c(), 2)); };
        t[STORE16] = [](VM& v, I i) { v.heap.write(v.ua(i) + i.c(), v.ub(i), 2); };
        t[LOAD32]  = [](VM& v, I i) { v.setUintA(i, v.heap.read(v.ub(i) + i.c(), 4)); };
        t[STORE32] = [](VM& v, I i) { v.heap.write(v.ua(i) + i.c(), v.ub(i), 4); };
        t[LOAD64]  = [](VM& v, I i) { v.setUintA(i, v.heap.read(v.ub(i) + i.c(), 8)); };
        t[STORE64] = [](VM& v, I i) { v.heap.write(v.ua(i) + i.c(), v.ub(i), 8); };

        return t;
    }();
    return t;
}

bool VM::step() {
    const Instruction& ins = program.code[pc++];
    Opcode op = ins.opcode();

    if (op >= handlers().size() || handlers()[op] == nullptr) {
        throw VMError("unknown opcode " + std::to_string(op), pc - 1, ins);
    }

    try {
        handlers()[op](*this, ins);
    } catch (const HeapError& e) {
        throw VMError(std::string("heap: ") + e.what(), pc - 1, ins);
    }

    return !stoped;
}

void VM::run() {
    while (pc < program.code.size()) {
        if (!step()) {
            break;
        }
    }
}
