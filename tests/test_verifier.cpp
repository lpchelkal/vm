#include <gtest/gtest.h>
#include <fstream>
#include <cstdio>
#include <cstdint>
#include "verifier/verifier.h"
#include "loader/loader.h"

namespace {
std::vector<VerifyError> verifyAsm(const std::string& code) {
    std::ofstream out("tmp_ver.vm");
    out << code;
    out.close();
    Program p = load_program("tmp_ver.vm");
    std::remove("tmp_ver.vm");
    return Verifier(p).verify();
}

bool hasSeverity(const std::vector<VerifyError>& errs, Severity s) {
    for (const auto& e : errs) {
        if (e.severity == s) return true;
    }
    return false;
}
}

TEST(VerifierSuite, EmptyAndStructuralErrors) {
    Program empty;
    EXPECT_TRUE(hasSeverity(Verifier(empty).verify(), Severity::Error));
    EXPECT_TRUE(hasSeverity(verifyAsm("LI 0 10\n"), Severity::Error));
    EXPECT_TRUE(hasSeverity(verifyAsm("JMP 50\nSTP\n"), Severity::Error));
    EXPECT_TRUE(hasSeverity(verifyAsm("LK 0 5\nSTP\n"), Severity::Error));

    Program badOp;
    badOp.code = {Instruction::ABC(static_cast<Opcode>(250), 0, 0, 0), Instruction::ABC(STP)};
    EXPECT_TRUE(hasSeverity(Verifier(badOp).verify(), Severity::Error));

    Program dirtyFields;
    dirtyFields.code = {Instruction::ABC(STP, 1, 2, 3)};
    EXPECT_TRUE(hasSeverity(Verifier(dirtyFields).verify(), Severity::Error));
}

TEST(VerifierSuite, ControlFlowWarningsAndLoops) {
    auto errsUnreach = verifyAsm(R"(
        JMP 2
        LI 0 1
        STP
    )");
    EXPECT_FALSE(hasSeverity(errsUnreach, Severity::Error));
    EXPECT_TRUE(hasSeverity(errsUnreach, Severity::Warning));

    auto errsInfLoop = verifyAsm(R"(
        LI 0 1
        JMP 1
    )");
    EXPECT_TRUE(hasSeverity(errsInfLoop, Severity::Error));

    auto errsCondLoop = verifyAsm(R"(
        LI 0 1
        JNZ 0 0
        STP
    )");
    EXPECT_FALSE(hasSeverity(errsCondLoop, Severity::Error));
}

TEST(VerifierSuite, TypeCheckingAndRootMap) {
    EXPECT_TRUE(hasSeverity(verifyAsm("CONST f 1.5\nLK 0 0\nADD 1 0 0\nSTP\n"), Severity::Error));
    EXPECT_TRUE(hasSeverity(verifyAsm("LI 0 1\nFADD 1 0 0\nSTP\n"), Severity::Error));
    EXPECT_TRUE(hasSeverity(verifyAsm("LI 0 1\nFREE 0\nSTP\n"), Severity::Error));
    EXPECT_TRUE(hasSeverity(verifyAsm("LI 0 1\nLOAD64 1 0 0\nSTP\n"), Severity::Error));

    // Слияние разных типов в Any разрешает операции без Severity::Error
    auto errsAny = verifyAsm(R"(
        CONST f 2.5
        LI 0 1
        JNZ 0 3
        LI 1 10
        JMP 5
        LK 1 0
        ADD 2 1 1
        STP
    )");
    EXPECT_FALSE(hasSeverity(errsAny, Severity::Error));

    Program ptrProg;
    ptrProg.code = {
        Instruction::AD(LI, 0, 16),
        Instruction::ABC(ALLOC, 1, 0),
        Instruction::ABC(ALLOC, 2, 0),
        Instruction::AD(CALL, 3, 2),
        Instruction::ABC(FREE, 1),
        Instruction::ABC(FREE, 2),
        Instruction::ABC(STP)
    };
    Verifier v(ptrProg);
    auto errsPtr = v.verify();
    EXPECT_FALSE(hasSeverity(errsPtr, Severity::Error));
    EXPECT_FALSE(v.ptr_roots().empty());
}

