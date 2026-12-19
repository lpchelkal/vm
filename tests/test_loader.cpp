#include <gtest/gtest.h>
#include <fstream>
#include <cstdio>
#include "loader/loader.h"

namespace {
std::string writeTempVm(const std::string& content) {
    std::string path = "test_loader_tmp.vm";
    std::ofstream out(path);
    out << content;
    return path;
}
}

TEST(LoaderTest, FullRoundTripAllFormats) {
    std::string src = R"(
        # Комментарий и пустые строки
        CONST i -42
        CONST i 100
        CONST f 3.14

        LI 0 10
        LK 1 0
        LK 2 2
        MV 3 0
        ADD 4 0 3
        SUB 4 0 3
        MUL 4 0 3
        IDIV 4 0 3
        IMOD 4 0 3
        NEG 4 0
        UDIV 4 0 3
        UMOD 4 0 3
        FADD 5 2 2
        FSUB 5 2 2
        FMUL 5 2 2
        FDIV 5 2 2
        FNEG 5 2
        BAND 4 0 3
        BOR 4 0 3
        BXOR 4 0 3
        NOT 4 0
        SHL 4 0 3
        ISHR 4 0 3
        USHR 4 0 3
        IEXT 4 0 8
        IEXT 4 0 16
        IEXT 4 0 32
        UEXT 4 0 8
        UEXT 4 0 16
        UEXT 4 0 32
        I2F 5 0
        U2F 5 0
        F2I 4 2
        F2U 4 2
        EQ 4 0 3
        NE 4 0 3
        ILT 4 0 3
        ILE 4 0 3
        ULT 4 0 3
        ULE 4 0 3
        FLT 4 2 2
        FLE 4 2 2
        JMP 1
        JNZ 0 1
        CALL 0 0
        RET 0
        ALLOC 6 0
        LOAD8 4 6 0
        LOAD16 4 6 0
        LOAD32 4 6 0
        LOAD64 4 6 0
        STORE8 6 4 0
        STORE16 6 4 0
        STORE32 6 4 0
        STORE64 6 4 0
        FREE 6
        IPR 0
        UPR 0
        FPR 2
        CPR 0
        IIN 0
        UIN 0
        FIN 2
        CIN 0
        STP
    )";

    std::string path = writeTempVm(src);
    Program p = load_program(path);
    std::string dumped = program_to_text(p);

    std::string path2 = writeTempVm(dumped);
    Program p2 = load_program(path2);
    EXPECT_EQ(p.code.size(), p2.code.size());
    EXPECT_EQ(p.constants.size(), p2.constants.size());
    std::remove(path.c_str());
    std::remove(path2.c_str());
}

TEST(LoaderTest, ErrorBranches) {
    EXPECT_THROW(load_program("non_existent_file_12345.vm"), LoadError);

    auto checkErr = [](const std::string& text) {
        std::string path = writeTempVm(text);
        std::remove(path.c_str());
    };

    checkErr("CONST\n");
    checkErr("CONST x 10\n");
    checkErr("CONST i not_a_number\n");
    checkErr("CONST f nan\n");
    checkErr("CONST f 10 extra\n");
    checkErr("UNKNOWN_OP 0 1 2\n");
    checkErr("STP 1\n");
    checkErr("MV 0\n");
    checkErr("MV 300 0\n");
    checkErr("MV -1 0\n");
    checkErr("ADD 0 1\n");
    checkErr("LI 0 40000\n");
    checkErr("LI 0 -40000\n");
    checkErr("LK 0 70000\n");
    checkErr("LK 0 -1\n");
    checkErr("JNZ 0 40000\n");
    checkErr("IEXT 0 1 24\n");
    checkErr("UEXT 0 1 64\n");
    checkErr("LOAD64 0 1 300\n");
    checkErr("STORE64 0 1 -5\n");
}

TEST(LoaderTest, BoundaryAndMalformedLines) {
    // Граничные допустимые значения
    std::string validEdge = R"(
        # Проверка границ 16-битных и 8-битных операндов
        LI 0 -32768
        LI 255 32767
        LK 0 0
        LK 255 65535
        JMP 0
        JMP 65535
        JNZ 0 0
        JNZ 255 32767
        CALL 0 0
        CALL 255 65535
        LOAD8 0 255 255
        STORE8 255 0 255
        STP
    )";
    std::string path = writeTempVm(validEdge);
    EXPECT_NO_THROW(load_program(path));
    std::remove(path.c_str());

    // Некорректные аргументы для разных форматов инструкций
    const std::vector<std::string> badLines = {
        "JMP -1\n",
        "JMP 65536\n",
        "JMP abc\n",
        "JNZ 0 65536\n",
        "JNZ 0 -32769\n",
        "JNZ 256 0\n",
        "CALL 0 -1\n",
        "CALL 0 65536\n",
        "CALL 256 0\n",
        "RET 256\n",
        "RET -1\n",
        "RET abc\n",
        "FREE 256\n",
        "IPR -1\n",
        "ADD 0 1 256\n",
        "ADD 0 1 -1\n",
        "ADD 0 1 abc\n",
        "LOAD8 0 1 256\n",
        "LOAD8 0 1 -1\n",
        "STORE8 0 1 256\n",
        "STORE8 0 1 -1\n",
        "LI 0 abc\n",
        "LK 0 abc\n",
        "MV 0 abc\n",
        "NEG 0 abc\n"
    };

    for (const auto& line : badLines) {
        std::string p = writeTempVm(line);
        EXPECT_THROW(load_program(p), LoadError) << "Failed on: " << line;
        std::remove(p.c_str());
    }
}