#include "loader.h"
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>



namespace {

const int64_t MAX_REGISTER = 255;

using Args = std::vector<std::string>;
using FieldParser = int64_t (*)(const std::string&, size_t);

struct Fields {
    FieldParser a = nullptr;
    FieldParser b = nullptr;
    FieldParser c = nullptr;
    FieldParser d = nullptr;

    size_t count() const {
        return (a ? 1 : 0) + (b ? 1 : 0) + (c ? 1 : 0) + (d ? 1 : 0);
    }
};

struct OpInfo {
    Opcode op;
    Fields fields;
    bool d_signed = false;
};

Instruction build(Opcode op, const Args& args, const Fields& f, size_t line) {
    size_t i = 0;

    if(f.d) {
        const uint8_t a = f.a ? static_cast<uint8_t>(f.a(args[i++], line)) : 0;
        const int32_t d = static_cast<int32_t>(f.d(args[i], line));
        return Instruction::AD(op, a, d);
    }

    const uint8_t a = f.a ? static_cast<uint8_t>(f.a(args[i++], line)) : 0;
    const uint8_t b = f.b ? static_cast<uint8_t>(f.b(args[i++], line)) : 0;
    const uint8_t c = f.c ? static_cast<uint8_t>(f.c(args[i++], line)) : 0;
    return Instruction::ABC(op, a, b, c);
}

int64_t parse_int(const std::string& token, size_t line) {
    size_t end = 0;
    try {
        const long long value = std::stoll(token, &end);
        if(end == token.size()) return static_cast<int64_t>(value);
    }
    catch (const std::exception&) {}
    throw LoadError("invalid integer '" + token + "'", line);
}

double parse_double(const std::string& token, size_t line) {
    size_t end = 0;
    try {
        const double value = std::stod(token, &end);
        if(end == token.size() && std::isfinite(value)) return value;
    }
    catch(const std::exception&) {}
    throw LoadError("invalid float '" + token + "'", line);
}

Constant parse_constant(const Args& args, size_t line) {
    if(args.size() != 2)
        throw LoadError("'CONST' expects 2 arguments", line);
    if(args[0] == "i")
        return {Constant::Type::Int, Value::Int(parse_int(args[1], line))};
    if(args[0] == "f")
        return {Constant::Type::Float, Value::Float(parse_double(args[1], line))};
    throw LoadError("invalid constant type (expected 'i' or 'f')", line);
}

int64_t parse_range(const std::string& token, size_t line, int64_t low, int64_t high, const char* what) {
    const int64_t value = parse_int(token, line);
    if(value < low || value > high)
        throw LoadError(std::string(what) + " out of range: " + token, line);
    return value;
}

int64_t parse_register(const std::string& token, size_t line) {
    return parse_range(token, line, 0, MAX_REGISTER, "register");
}

int64_t parse_signed16(const std::string& token, size_t line) {
    return parse_range(token, line, -32768, 32767, "immediate");
}

int64_t parse_unsigned16(const std::string& token, size_t line) {
    return parse_range(token, line, 0, 65535, "immediate");
}

int64_t parse_offset(const std::string& token, size_t line) {
    return parse_range(token, line, 0, 255, "offset");
}

int64_t parse_width(const std::string& token, size_t line) {
    const int64_t value = parse_int(token, line);
    if(value != 8 && value != 16 && value != 32)
        throw LoadError("width must be 8, 16 or 32: " + token, line);
    return value;
}

const std::unordered_map<std::string, OpInfo> ops = {
    {"STP",      {STP,     {nullptr,         nullptr,         nullptr,         nullptr},             false}},

    {"MV",       {MV,      {parse_register,  parse_register,  nullptr,         nullptr},             false}},
    {"LI",       {LI,      {parse_register,  nullptr,         nullptr,         parse_signed16},      true}},
    {"LF",       {LF,      {parse_register,  nullptr,         nullptr,         parse_signed16},      true}},
    {"LK",       {LK,      {parse_register,  nullptr,         nullptr,         parse_unsigned16},    false}},

    {"JMP",      {JMP,     {nullptr,         nullptr,         nullptr,         parse_unsigned16},    false}},
    {"JZ",       {JZ,      {parse_register,  nullptr,         nullptr,         parse_unsigned16},    false}},
    {"JNZ",      {JNZ,     {parse_register,  nullptr,         nullptr,         parse_unsigned16},    false}},

    {"ADD",      {ADD,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"SUB",      {SUB,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"MUL",      {MUL,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"NEG",      {NEG,     {parse_register,  parse_register,  nullptr,         nullptr},             false}},
    {"IDIV",     {IDIV,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"IMOD",     {IMOD,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"UDIV",     {UDIV,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"UMOD",     {UMOD,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},

    {"FADD",     {FADD,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"FSUB",     {FSUB,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"FMUL",     {FMUL,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"FDIV",     {FDIV,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"FNEG",     {FNEG,    {parse_register,  parse_register,  nullptr,         nullptr},             false}},

    {"I2F",      {I2F,     {parse_register,  parse_register,  nullptr,         nullptr},             false}},
    {"F2I",      {F2I,     {parse_register,  parse_register,  nullptr,         nullptr},             false}},
    {"U2F",      {U2F,     {parse_register,  parse_register,  nullptr,         nullptr},             false}},
    {"F2U",      {F2U,     {parse_register,  parse_register,  nullptr,         nullptr},             false}},

    {"EQ",       {EQ,      {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"NE",       {NE,      {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"ILT",      {ILT,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"ILE",      {ILE,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"ULT",      {ULT,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"ULE",      {ULE,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},

    {"FEQ",      {FEQ,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"FNE",      {FNE,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"FLT",      {FLT,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"FLE",      {FLE,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},

    {"IIN",      {IIN,     {parse_register,  nullptr,         nullptr,         nullptr},             false}},
    {"UIN",      {UIN,     {parse_register,  nullptr,         nullptr,         nullptr},             false}},
    {"FIN",      {FIN,     {parse_register,  nullptr,         nullptr,         nullptr},             false}},
    {"CIN",      {CIN,     {parse_register,  nullptr,         nullptr,         nullptr},             false}},

    {"IPR",      {IPR,     {parse_register,  nullptr,         nullptr,         nullptr},             false}},
    {"UPR",      {UPR,     {parse_register,  nullptr,         nullptr,         nullptr},             false}},
    {"FPR",      {FPR,     {parse_register,  nullptr,         nullptr,         nullptr},             false}},
    {"CPR",      {CPR,     {parse_register,  nullptr,         nullptr,         nullptr},             false}},

    {"NOT",      {NOT,     {parse_register,  parse_register,  nullptr,         nullptr},             false}},
    {"BAND",     {BAND,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"BOR",      {BOR,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"BXOR",     {BXOR,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"SHL",      {SHL,     {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"ISHR",     {ISHR,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},
    {"USHR",     {USHR,    {parse_register,  parse_register,  parse_register,  nullptr},             false}},

    {"IEXT",     {IEXT,    {parse_register,  parse_register,  parse_width,     nullptr},             false}},
    {"UEXT",     {UEXT,    {parse_register,  parse_register,  parse_width,     nullptr},             false}},
    {"F32",      {F32,     {parse_register,  parse_register,  nullptr,         nullptr},             false}},

    {"CALL",     {CALL,    {parse_register,  nullptr,         nullptr,         parse_unsigned16},    false}},
    {"RET",      {RET,     {parse_register,  nullptr,         nullptr,         nullptr},             false}},

    {"ALLOC",    {ALLOC,   {parse_register,  parse_register,  nullptr,         nullptr},             false}},
    {"FREE",     {FREE,    {parse_register,  nullptr,         nullptr,         nullptr},             false}},

    {"LOAD8",    {LOAD8,   {parse_register,  parse_register,  parse_offset,    nullptr},             false}},
    {"STORE8",   {STORE8,  {parse_register,  parse_register,  parse_offset,    nullptr},             false}},
    {"LOAD16",   {LOAD16,  {parse_register,  parse_register,  parse_offset,    nullptr},             false}},
    {"STORE16",  {STORE16, {parse_register,  parse_register,  parse_offset,    nullptr},             false}},
    {"LOAD32",   {LOAD32,  {parse_register,  parse_register,  parse_offset,    nullptr},             false}},
    {"STORE32",  {STORE32, {parse_register,  parse_register,  parse_offset,    nullptr},             false}},
    {"LOAD64",   {LOAD64,  {parse_register,  parse_register,  parse_offset,    nullptr},             false}},
    {"STORE64",  {STORE64, {parse_register,  parse_register,  parse_offset,    nullptr},             false}},
};

const std::unordered_map<Opcode, std::pair<std::string, const OpInfo*>>& reverse_ops() {
    static const auto table = [] {
        std::unordered_map<Opcode, std::pair<std::string, const OpInfo*>> result;
        for(const auto& [name, info] : ops)
            result[info.op] = {name, &info};
        return result;
    }();
    return table;
}

std::string format_int(int64_t value) {
    char buffer[32];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
    if(result.ec != std::errc())
        throw LoadError("cannot format integer", 0);
    return std::string(buffer, result.ptr);
}

std::string format_float(double value) {
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::general);
    if(result.ec != std::errc())
        throw LoadError("cannot format float", 0);
    return std::string(buffer, result.ptr);
}

}  // namespace

Program load_program(const std::string& path) {
    std::ifstream file(path);
    if(!file.is_open()) {
        throw LoadError("cannot open file '" + path + "'", 0);
    }

    Program program;
    std::string line;
    size_t count = 0;

    while(std::getline(file, line)) {
        count++;

        const auto comment = line.find_first_of("#");
        if(comment != std::string::npos)
            line.resize(comment);

        std::istringstream line_iss(line);
        std::string op_code;
        if(!(line_iss >> op_code))
            continue;

        Args args;
        for(std::string arg; line_iss >> arg;)
            args.push_back(std::move(arg));

        if(op_code == "CONST") {
            program.constants.push_back(parse_constant(args, count));
            continue;
        }

        const auto found = ops.find(op_code);
        if(found == ops.end())
            throw LoadError("unknown instruction '" + op_code + "'", count);

        const OpInfo& info = found->second;
        if(args.size() != info.fields.count())
            throw LoadError("the number of arguments did not match", count);
        program.code.push_back(build(info.op, args, info.fields, count));
    }
    return program;
}

std::string program_to_text(const Program& program) {
    std::ostringstream out;

    for(const Constant& constant : program.constants) {
        if(constant.type == Constant::Type::Int) {
            out << "CONST i " << format_int(constant.value.asInt()) << '\n';
            continue;
        }

        const double value = constant.value.asFloat();
        if(!std::isfinite(value))
            throw LoadError("cannot save non-finite float constant", 0);
        out << "CONST f " << format_float(value) << '\n';
    }

    for(const Instruction& instruction : program.code) {
        const auto& table = reverse_ops();
        const auto found = table.find(instruction.opcode());
        if(found == table.end())
            throw LoadError("cannot save unknown opcode " + std::to_string(static_cast<int>(instruction.opcode())), 0);

        const std::string& name = found->second.first;
        const OpInfo& info = *found->second.second;

        out << name;
        if(info.fields.d) {
            if(info.fields.a)
                out << ' ' << static_cast<int>(instruction.a());
            const int64_t value = info.d_signed ? instruction.sd() : instruction.d();
            out << ' ' << format_int(value);
        }
        else {
            if(info.fields.a)
                out << ' ' << static_cast<int>(instruction.a());
            if(info.fields.b)
                out << ' ' << static_cast<int>(instruction.b());
            if(info.fields.c)
                out << ' ' << static_cast<int>(instruction.c());
        }
        out << '\n';
    }

    return out.str();
}

void save_program(const Program& program, const std::string& path) {
    const std::string text = program_to_text(program);

    std::ofstream file(path);
    if(!file.is_open())
        throw LoadError("cannot open file '" + path + "'", 0);

    file << text;
    if(!file)
        throw LoadError("cannot write file '" + path + "'", 0);
}
