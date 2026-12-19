#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "compiler/generator.h"
#include "compiler/lexer.h"
#include "compiler/parser.h"
#include "core/vm.h"
#include "loader/loader.h"
#include "verifier/verifier.h"

const char* USAGE =
    "usage: vm [-S] [-W] [--no-verify] <file.go | file.vm>\n"
    "  -S           print the program as .vm instead of running it\n"
    "  -W           show verifier warnings\n"
    "  --no-verify  skip the verifier\n";

enum ExitCode {
    EXIT_OK = 0,
    EXIT_USAGE = 1,
    EXIT_COMPILE = 2,
    EXIT_VERIFY = 3,
    EXIT_RUNTIME = 4,
};

Program compile(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("cannot open file");
    }
    std::stringstream source;
    source << file.rdbuf();
    return Generator().generate(Parser(Lexer(source.str()).tokenize()).parse());
}

int main(int argc, char** argv) {
    std::string input;
    bool emit = false;
    bool verify = true;
    bool warnings = false;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            std::cout << USAGE;
            return EXIT_OK;
        } else if (arg == "-S") {
            emit = true;
        } else if (arg == "-W") {
            warnings = true;
        } else if (arg == "--no-verify") {
            verify = false;
        } else if (arg[0] != '-' && input.empty()) {
            input = arg;
        } else {
            std::cerr << "error: unexpected argument '" << arg << "'\n"
                      << USAGE;
            return EXIT_USAGE;
        }
    }
    if (input.empty()) {
        std::cerr << USAGE;
        return EXIT_USAGE;
    }

    Program program;
    try {
        program = input.ends_with(".go") ? compile(input) : load_program(input);
    } catch (const std::exception& e) {
        std::cerr << input << ": " << e.what() << "\n";
        return EXIT_COMPILE;
    }

    Verifier verifier(program);
    if (verify) {
        bool ok = true;
        for (const VerifyError& e : verifier.verify()) {
            if (e.severity == Severity::Error) {
                std::cerr << "verify error at " << e.pc << ": " << e.message << "\n";
                ok = false;
            } else if (warnings) {
                std::cerr << "verify warning at " << e.pc << ": " << e.message << "\n";
            }
        }
        if (!ok) {
            return EXIT_VERIFY;
        }
    }

    if (emit) {
        std::cout << program_to_text(program);
        return EXIT_OK;
    }

    try {
        VM(program, verify ? verifier.ptr_roots() : Verifier::RootMap{}, verify).run();
    } catch (const VMError& e) {
        std::cout.flush();
        std::cerr << "runtime error at " << e.getPc() << ": " << e.what() << "\n";
        return EXIT_RUNTIME;
    }
    return EXIT_OK;
}
