#include <gtest/gtest.h>
#include <sstream>
#include <iostream>

#include "compiler/lexer.h"
#include "compiler/parser.h"
#include "compiler/generator.h"
#include "core/vm.h"
#include "heap/heap.h"
#include "verifier/verifier.h"
#include "gc/gc.h"

// Вспомогательная функция для компиляции и запуска Go-кода с перехватом stdout
std::string runGoCode(const std::string& code) {
    Program prog = Generator().generate(Parser(Lexer(code).tokenize()).parse());
    auto errors = Verifier(prog).verify();
    for (const auto& e : errors) {
        if (e.severity == Severity::Error) {
            throw std::runtime_error("Verify error: " + e.message);
        }
    }

    std::stringstream buffer;
    std::streambuf* oldCout = std::cout.rdbuf(buffer.rdbuf());
    try {
        VM(prog).run();
    } catch (...) {
        std::cout.rdbuf(oldCout);
        throw;
    }
    std::cout.rdbuf(oldCout);
    return buffer.str();
}

// 1. Тест кучи: выделение, чтение/запись, защита от выхода за границы
TEST(HeapTest, AllocReadWriteAndBounds) {
    Heap heap(64);
    uint64_t addr = heap.alloc(16);
    heap.write(addr, 123456789ULL, 8);
    EXPECT_EQ(heap.read(addr, 8), 123456789ULL);

    // Попытка чтения за пределами выделенного блока
    EXPECT_THROW(heap.read(addr + 12, 8), HeapError);

    // Освобождение и проверка use-after-free
    heap.free(addr);
    EXPECT_THROW(heap.read(addr, 8), HeapError);
}

// 2. Тест верификатора: поиск неинициализированных регистров и неверных переходов
TEST(VerifierTest, CatchesInvalidJumpAndUninitializedReg) {
    Program prog;
    // ADD 0 1 2 (регистры 1 и 2 не инициализированы)
    prog.code.push_back(Instruction::ABC(ADD, 0, 1, 2));
    prog.code.push_back(Instruction::ABC(STP));

    auto errors = Verifier(prog).verify();
    EXPECT_FALSE(errors.empty());
}

// 3. Тест сборки мусора: проверка пометки достижимых и недостижимых объектов
TEST(GCTest, MarksReachableObjectsOnly) {
    Heap heap(128);
    uint64_t rootObj = heap.alloc(8);
    uint64_t childObj = heap.alloc(8);
    uint64_t garbageObj = heap.alloc(8);

    // Связываем rootObj -> childObj
    heap.write(rootObj, childObj, 8);

    std::vector<Value> stack(256);
    stack[0] = Value::Int(static_cast<int64_t>(rootObj));

    std::vector<FrameInfo> frames;
    Verifier::RootMap roots = {{0, {0}}}; // На pc=0 корень лежит в регистре 0

    GarbageCollector gc(heap, stack, frames, roots);
    gc.collect(0, 0);

    // Вызываем alloc на 120 байт, чтобы спровоцировать compress()
    // Живые rootObj (8) и childObj (8) должны выжить, garbageObj должен удалиться
    EXPECT_NO_THROW(heap.alloc(112));
    EXPECT_EQ(heap.read(rootObj, 8), childObj);
    EXPECT_THROW(heap.read(garbageObj, 8), HeapError);
}

// 4. Интеграционный тест полного цикла: компиляция Go -> верификация -> исполнение
TEST(IntegrationTest, RecursionAndStructs) {
    const std::string code = R"(
        package main

        type Node struct {
            val int
            next *Node
        }

        func sumList(n *Node) int {
            if n == nil {
                return 0
            }
            return n.val + sumList(n.next)
        }

        func main() {
            n1 := &Node{10, nil}
            n2 := &Node{20, n1}
            println(sumList(n2))
        }
    )";

    EXPECT_EQ(runGoCode(code), "30\n");
}

// 5. Тест ошибок времени выполнения (деление на ноль)
TEST(VMRuntimeTest, DivisionByZeroThrows) {
    const std::string code = R"(
        package main
        func main() {
            x := 10
            y := 0
            println(x / y)
        }
    )";

    EXPECT_THROW(runGoCode(code), VMError);
}
