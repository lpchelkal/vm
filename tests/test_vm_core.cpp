#include <gtest/gtest.h>
#include <cmath>
#include <limits>
#include <sstream>
#include <iostream>
#include <fstream>
#include "core/vm.h"
#include "loader/loader.h"
#include "heap/heap.h"
#include "gc/gc.h"

namespace {
std::string execAsm(const std::string& asmCode, const std::string& input = "") {
    std::ofstream out("tmp_vm_core.vm");
    out << asmCode;
    out.close();

    Program p = load_program("tmp_vm_core.vm");
    std::remove("tmp_vm_core.vm");

    std::istringstream inBuf(input);
    std::ostringstream outBuf;
    auto* oldIn = std::cin.rdbuf(inBuf.rdbuf());
    auto* oldOut = std::cout.rdbuf(outBuf.rdbuf());
    try {
        VM(p).run();
    } catch (...) {
        std::cin.rdbuf(oldIn);
        std::cout.rdbuf(oldOut);
        throw;
    }
    std::cin.rdbuf(oldIn);
    std::cout.rdbuf(oldOut);
    return outBuf.str();
}
}

TEST(VMCoreTest, ArithmeticLogicAndMemory) {
    std::string code = R"(
        CONST i 100
        CONST i 30
        CONST f 5.5
        CONST f 2.0

        LK 0 0
        LK 1 1
        SUB 2 0 1
        MUL 3 0 1
        IDIV 4 0 1
        IMOD 5 0 1
        NEG 6 1
        UDIV 7 0 1
        UMOD 8 0 1

        LK 10 2
        LK 11 3
        FADD 12 10 11
        FSUB 13 10 11
        FMUL 14 10 11
        FDIV 15 10 11
        FNEG 16 11

        BAND 17 0 1
        BOR 18 0 1
        BXOR 19 0 1
        NOT 20 0

        LI 21 2
        SHL 22 0 21
        ISHR 23 6 21
        USHR 24 0 21

        LI 25 -5
        IEXT 26 25 8
        IEXT 27 25 16
        IEXT 28 25 32
        UEXT 29 25 8
        UEXT 30 25 16
        UEXT 31 25 32

        I2F 32 0
        U2F 33 0
        F2I 34 10
        F2U 35 10

        EQ 36 0 0
        NE 37 0 1
        ILT 38 6 0
        ILE 39 0 0
        ULT 40 1 0
        ULE 41 0 0
        FLT 42 11 10
        FLE 43 10 10

        LI 50 16
        ALLOC 51 50
        LI 52 255
        STORE8 51 52 0
        LOAD8 53 51 0
        STORE16 51 52 2
        LOAD16 54 51 2
        STORE32 51 52 4
        LOAD32 55 51 4
        STORE64 51 52 8
        LOAD64 56 51 8
        FREE 51

        IPR 4
        IPR 34
        UPR 56
        STP
    )";

    std::string out = execAsm(code);
    EXPECT_EQ(out, "35255");
}

TEST(VMCoreTest, IOAndRuntimeErrors) {
    std::string ioCode = R"(
        IIN 0
        UIN 1
        FIN 2
        CIN 3
        IPR 0
        UPR 1
        FPR 2
        CPR 3
        STP
    )";
    EXPECT_EQ(execAsm(ioCode, "-7 42 1.25Z"), "-7421.25Z");

    // Ошибки ввода
    EXPECT_THROW(execAsm("IIN 0\nSTP\n", "abc"), VMError);
    EXPECT_THROW(execAsm("UIN 0\nSTP\n", "abc"), VMError);
    EXPECT_THROW(execAsm("FIN 0\nSTP\n", "abc"), VMError);

    // Деление на ноль и переполнение
    EXPECT_THROW(execAsm("LI 0 10\nLI 1 0\nIDIV 2 0 1\nSTP\n"), VMError);
    EXPECT_THROW(execAsm("LI 0 10\nLI 1 0\nIMOD 2 0 1\nSTP\n"), VMError);
    EXPECT_THROW(execAsm("LI 0 10\nLI 1 0\nUDIV 2 0 1\nSTP\n"), VMError);
    EXPECT_THROW(execAsm("LI 0 10\nLI 1 0\nUMOD 2 0 1\nSTP\n"), VMError);
    EXPECT_THROW(execAsm("CONST i -9223372036854775808\nLK 0 0\nLI 1 -1\nIDIV 2 0 1\nSTP\n"), VMError);
    EXPECT_THROW(execAsm("CONST i -9223372036854775808\nLK 0 0\nLI 1 -1\nIMOD 2 0 1\nSTP\n"), VMError);

    // Ошибки сдвигов и памяти
    EXPECT_THROW(execAsm("LI 0 1\nLI 1 -1\nSHL 2 0 1\nSTP\n"), VMError);
    EXPECT_THROW(execAsm("LI 0 1\nLI 1 -1\nISHR 2 0 1\nSTP\n"), VMError);
    EXPECT_THROW(execAsm("LI 0 1\nLI 1 -1\nUSHR 2 0 1\nSTP\n"), VMError);
    EXPECT_THROW(execAsm("LI 0 -5\nALLOC 1 0\nSTP\n"), VMError);
    EXPECT_THROW(execAsm("LI 0 123\nFREE 0\nSTP\n"), VMError);
    EXPECT_THROW(execAsm("LI 0 123\nLOAD8 1 0 0\nSTP\n"), VMError);

    // Прямая проверка VMError на неверную ширину в IEXT/UEXT
    Program badExt1;
    badExt1.code = {Instruction::ABC(IEXT, 1, 0, 12), Instruction::ABC(STP)};
    EXPECT_THROW(VM(badExt1).run(), VMError);

    Program badExt2;
    badExt2.code = {Instruction::ABC(UEXT, 1, 0, 12), Instruction::ABC(STP)};
    EXPECT_THROW(VM(badExt2).run(), VMError);
}

TEST(VMCoreTest, FloatEdgeCasesAndHeapGC) {
    Program p;
    p.constants = {
        {Constant::Type::Float, Value::Float(std::nan(""))},
        {Constant::Type::Float, Value::Float(1e30)},
        {Constant::Type::Float, Value::Float(-1e30)},
        {Constant::Type::Float, Value::Float(9223372036854775808.0)}
    };
    p.code = {
        Instruction::AD(LK, 0, 0),
        Instruction::ABC(F2I, 1, 0),
        Instruction::ABC(F2U, 2, 0),
        Instruction::AD(LK, 0, 1),
        Instruction::ABC(F2I, 3, 0),
        Instruction::ABC(F2U, 4, 0),
        Instruction::AD(LK, 0, 2),
        Instruction::ABC(F2I, 5, 0),
        Instruction::ABC(F2U, 6, 0),
        Instruction::AD(LK, 0, 3),
        Instruction::ABC(F2U, 7, 0),
        Instruction::ABC(STP)
    };
    EXPECT_NO_THROW(VM(p).run());

    // Граничные ветки Heap и циклический GC
    Heap heap(64);
    EXPECT_THROW(heap.alloc(0), HeapError);
    EXPECT_THROW(heap.alloc(100), HeapError);
    uint64_t a = heap.alloc(8);
    uint64_t b = heap.alloc(8);
    EXPECT_THROW(heap.read(10, 8), HeapError);
    EXPECT_THROW(heap.free(10), HeapError);

    // Циклическая ссылка a <-> b
    heap.write(a, b, 8);
    heap.write(b, a, 8);
    heap.free(b);
    EXPECT_THROW(heap.free(b), HeapError);
    heap.alloc(56);
}

TEST(VMCoreTest, StackOverflowAndCallFrames) {
    // Бесконечная рекурсия через CALL -> должна вызвать VMError (stack overflow)
    Program p;
    p.code = {
        Instruction::AD(LI, 0, 1),
        Instruction::AD(CALL, 1, 0),
        Instruction::ABC(STP)
    };
    EXPECT_THROW(VM(p).run(), VMError);

    // Проверка сериализации всех опкодов в текст (program_to_text)
    Program full;
    full.constants = {{Constant::Type::Int, Value::Int(1)}, {Constant::Type::Float, Value::Float(1.5)}};
    for (int op = 0; op <= static_cast<int>(STP); ++op) {
        full.code.push_back(Instruction::ABC(static_cast<Opcode>(op), 0, 1, 2));
    }
    EXPECT_FALSE(program_to_text(full).empty());
}
