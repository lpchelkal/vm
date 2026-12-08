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

namespace {

enum ExitCode {
    EXIT_OK = 0,
    EXIT_USAGE = 1,
    EXIT_COMPILE = 2,
    EXIT_LOAD = 3,
    EXIT_VERIFY = 4,
    EXIT_RUNTIME = 5,
};

struct Options {
    std::string input;
    std::string output;
    bool emit = false;
    bool verify = true;
    bool warnings = false;
};

void usage(std::ostream& out) {
    out << "usage: vm [options] <file.go | file.vm>\n"
           "\n"
           "  -S            print the program as .vm text instead of running it\n"
           "  -o <file>     save the program to <file> instead of running it\n"
           "  --no-verify   skip the verifier\n"
           "  -W            show verifier warnings\n"
           "  -h, --help    show this help\n";
}

bool parseArgs(int argc, char** argv, Options& opt) {
    for (int i = 1; i < argc; i++) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            return false;
        } else if (arg == "-S") {
            opt.emit = true;
        } else if (arg == "-o") {
            if (++i == argc) {
                std::cerr << "error: -o needs a file name\n";
                return false;
            }
            opt.output = argv[i];
        } else if (arg == "--no-verify") {
            opt.verify = false;
        } else if (arg == "-W") {
            opt.warnings = true;
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "error: unknown option '" << arg << "'\n";
            return false;
        } else if (opt.input.empty()) {
            opt.input = arg;
        } else {
            std::cerr << "error: more than one input file\n";
            return false;
        }
    }
    if (opt.input.empty()) {
        std::cerr << "error: no input file\n";
        return false;
    }
    return true;
}

bool endsWith(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

Program compileGo(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("cannot open file");
    }
    std::stringstream source;
    source << file.rdbuf();

    ast::Module module = Parser(Lexer(source.str()).tokenize()).parse();
    return Generator().generate(module);
}

bool verify(const Program& program, bool showWarnings) {
    bool ok = true;
    for (const VerifyError& e : Verifier(program).verify()) {
        if (e.severity == Severity::Error) {
            std::cerr << "verify error at " << e.pc << ": " << e.message << "\n";
            ok = false;
        } else if (showWarnings) {
            std::cerr << "verify warning at " << e.pc << ": " << e.message << "\n";
        }
    }
    return ok;
}

}

int main(int argc, char** argv) {
    Options opt;
    if (!parseArgs(argc, argv, opt)) {
        usage(std::cerr);
        return EXIT_USAGE;
    }

    Program program;
    if (endsWith(opt.input, ".go")) {
        try {
            program = compileGo(opt.input);
        } catch (const std::exception& e) {
            std::cerr << opt.input << ": " << e.what() << "\n";
            return EXIT_COMPILE;
        }
    } else if (endsWith(opt.input, ".vm")) {
        try {
            program = load_program(opt.input);
        } catch (const LoadError& e) {
            std::cerr << opt.input << ": " << e.what() << "\n";
            return EXIT_LOAD;
        }
    } else {
        std::cerr << "error: expected a .go or .vm file\n";
        return EXIT_USAGE;
    }

    if (opt.verify && !verify(program, opt.warnings)) {
        return EXIT_VERIFY;
    }

    if (opt.emit) {
        std::cout << program_to_text(program);
        return EXIT_OK;
    }
    if (!opt.output.empty()) {
        try {
            save_program(program, opt.output);
        } catch (const std::exception& e) {
            std::cerr << "error: " << e.what() << "\n";
            return EXIT_USAGE;
        }
        return EXIT_OK;
    }

    try {
        VM(program).run();
    } catch (const VMError& e) {
        std::cout.flush();
        std::cerr << "runtime error at " << e.getPc() << ": " << e.what() << "\n";
        return EXIT_RUNTIME;
    }
    return EXIT_OK;
}
