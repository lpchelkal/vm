#include <gtest/gtest.h>
#include <sstream>
#include <iostream>
#include "compiler/lexer.h"
#include "compiler/parser.h"
#include "compiler/generator.h"
#include "verifier/verifier.h"
#include "core/vm.h"

namespace {
std::string compileAndRun(const std::string& src) {
    auto tokens = Lexer(src).tokenize();
    auto ast = Parser(tokens).parse();
    Program prog = Generator().generate(ast);
    auto errs = Verifier(prog).verify();
    for (const auto& e : errs) {
        if (e.severity == Severity::Error) {
            throw std::runtime_error(e.message);
        }
    }
    std::ostringstream out;
    auto* oldOut = std::cout.rdbuf(out.rdbuf());
    try {
        VM(prog).run();
    } catch (...) {
        std::cout.rdbuf(oldOut);
        throw;
    }
    std::cout.rdbuf(oldOut);
    return out.str();
}
}

TEST(CompilerSuite, FullLanguageFeatures) {
    std::string code = R"(
        package main

        type Box struct {
            a int
            b int
        }

        func helper(x int, y int) int {
            res := x + y
            res += 5
            res -= 2
            res *= 2
            res = res + 1
            res = res - 1
            return res
        }

        func main() {
            // Строчный комментарий
            b := &Box{10, 20}
            b.a = 15
            v := helper(b.a, b.b)

            if v > 10 && v != 0 || false {
                v = -v
                v = -v
            } else {
                v = 0
            }

            sum := 0
            for i := 0; i < 5; i++ {
                if i != 2 {
                    sum += i
                }
            }

            k := 0
            for k < 3 {
                k++
            }

            println(v, sum, k, v > 0)
        }
    )";

    std::string out = compileAndRun(code);
    EXPECT_FALSE(out.empty());
}

TEST(CompilerSuite, LexerAndParserTokens) {
    std::string tokensSrc = R"(
        package main
        func main() {
            f1 := 1.5e2
            f2 := 2e-3
            f3 := 3E+1
            s := "hello\n\t\"\\"
            println(1)
        }
    )";
    EXPECT_NO_THROW(Lexer(tokensSrc).tokenize());

    auto parseErr = [](const std::string& badSrc) {
        EXPECT_ANY_THROW({
            auto t = Lexer(badSrc).tokenize();
            Parser(t).parse();
        });
    };

    parseErr("package main\n func main() { s := \"unterminated }");
    parseErr("package main\n func main() { c := 'ab' }");
    parseErr("package main\n func main() { c := '\\x' }");
    parseErr("package main\n func main() { x := 1e+ }");
    parseErr("package main\n func main() { /* unclosed }");
    parseErr("package main\n func main() { @ }");
}

TEST(CompilerSuite, SemanticAndSyntaxErrors) {
    auto expectCompileErr = [](const std::string& src) {
        EXPECT_ANY_THROW({
            auto t = Lexer(src).tokenize();
            auto a = Parser(t).parse();
            Generator().generate(a);
        });
    };

    expectCompileErr("package main\n func () {}");
    expectCompileErr("package main\n type 123 struct {}");
    expectCompileErr("package main\n func main() { if { } }");
}

TEST(CompilerSuite, ExtraCompilerBranches) {
    std::string code = R"(
        package main

        type Node struct {
            val int
            next *Node
        }

        func id(x int) int {
            return x
        }

        func main() {
            var empty *Node = nil
            if empty == nil {
                print(0)
            }
            p := &Node{42, nil}
            if p != nil && (1 < 2 && 2 <= 2 && 3 > 2 && 3 >= 3) {
                print(p.val)
            }
            a := 10
            b := 3
            c := (a | b) ^ (a & b)
            flag := false
            if !flag || false {
                println(id(c))
            }
        }
    )";
    EXPECT_FALSE(compileAndRun(code).empty());

    auto expectErr = [](const std::string& src) {
        EXPECT_ANY_THROW({
            auto t = Lexer(src).tokenize();
            auto a = Parser(t).parse();
            Generator().generate(a);
        });
    };

    expectErr("package main\n type A struct { x UnknownType }\n func main() {}");
    expectErr("package main\n func f() {}\n func f() {}\n func main() {}");
    expectErr("package main\n func main() { unknownFunc() }");
    expectErr("package main\n func main() { if 123 { } }");
    expectErr("package main\n func main() { for ; 123; { } }");
    expectErr("package main\n func main() { y := nil.a }");
}

TEST(CompilerSuite, DeepSyntaxAndErrors) {
    std::string code = R"(
        package main

        type Pair struct {
            first int
            second bool
        }

        func emptyVoid() {
            return
        }

        func logicTest(a int, b int) bool {
            var x int = 10
            var y int
            y = 20
            var ok bool = true
            if (a < b && ok) || (a >= b && !ok) {
                emptyVoid()
                return true
            }
            return false
        }

        func main() {
            var p *Pair
            p = &Pair{100, true}
            if logicTest(p.first, 200) {
                println(p.first, p.second)
            }
        }
    )";
    EXPECT_FALSE(compileAndRun(code).empty());

    // Массовая проверка веток ошибок в Lexer, Parser и Generator
    const std::vector<std::string> badPrograms = {
        "",                                                     // пустой файл
        "package",                                              // нет имени пакета
        "package 123",                                          // число вместо пакета
        "package main\n type",                                  // обрыв на type
        "package main\n type S int",                            // не struct
        "package main\n type S struct { a }",                   // нет типа поля
        "package main\n type S struct { a int",                 // не закрыта }
        "package main\n func",                                  // обрыв на func
        "package main\n func f(a)",                             // нет типа параметра
        "package main\n func f(a int",                          // не закрыта )
        "package main\n func f() int { }",                      // нет return в не-void
        "package main\n func main() { var }",                   // обрыв на var
        "package main\n func main() { var x }",                 // нет типа в var
        "package main\n func main() { x := }",                  // пустое выражение :=
        "package main\n func main() { x := (1 + 2 }",           // не закрыта (
        "package main\n func main() { if true }",               // нет { после if
        "package main\n func main() { if true { } else }",      // нет { после else
        "package main\n func main() { for }",                   // пустой for без {
        "package main\n func main() { return 1, 2 }",           // лишняя запятая
        "package main\n func main() { f(1, ) }",                // висячая запятая
        "package main\n func main() { p := &Unknown{1} }",      // неизвестная структура
        "package main\n type S struct { a int }\n func main() { p := &S{1, 2} }", // лишние поля
        "package main\n func main() { x := 10\n x.a = 5 }",     // присваивание полю не-структуры
        "package main\n func main() { 10 = 20 }"                // невалидный lvalue
    };

    for (const auto& src : badPrograms) {
        EXPECT_ANY_THROW({
            auto t = Lexer(src).tokenize();
            auto a = Parser(t).parse();
            Generator().generate(a);
        }) << "Failed on: " << src;
    }
}

TEST(CompilerSuite, FloatsCastsAndPointers) {
    std::string code = R"(
        package main

        type Vec struct {
            x int
            y int
        }

        func makeVec(a int, b int) *Vec {
            return &Vec{a + b, a - b}
        }

        func main() {
            v := makeVec(10, 2)
            v.x = v.x * 2
            v.y = v.y / 2

            // Бесконечный цикл с выходом через return
            i := 0
            for {
                i++
                if i == 3 {
                    println(v.x, v.y, i)
                    return
                }
            }
        }
    )";
    EXPECT_FALSE(compileAndRun(code).empty());

    // Дополнительные ветки лексера (разные форматы чисел и символы)
    EXPECT_NO_THROW(Lexer("0 123 0.5 1e10 1.2e-3 \"str\" 'a' '\\t' '\\r' '\\0' '\\'' '\\\"'").tokenize());
}