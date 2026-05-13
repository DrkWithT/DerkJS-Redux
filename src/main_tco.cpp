#include <string>
#include <string_view>
#include <array>
#include <variant>
#include <print>
#include <fstream>
#include <sstream>
#include <iostream>

import derkjs_impl;

constexpr std::string_view fancy_name = " _              __\n"
                                        "| \\ _   _|    |(_\n"
                                        "|_/(/_ | |< \\_|__)\n";
constexpr std::size_t derkjs_gc_threshold = 144000; // ~ 2K heap objects
constexpr int derkjs_heap_count = 4096;


[[nodiscard]] std::string read_file(const std::string& file_path) {
    std::ifstream reader {file_path};
    std::ostringstream sout;
    std::string line;

    while (std::getline(reader, line)) {
        sout << line << '\n';
        line.clear();
    }

    return sout.str();
}


int main(int argc, char* argv[]) {
    using namespace DerkJS;
    namespace DerkJSNatives = DerkJS::Runtime::Intrinsics;

    if (argc < 2 || argc > 3) {
        std::println(std::cerr, "usage: ./derkjs [-v | [-d | -r] <script name>]");
        return 1;
    }

    Core::Driver driver {
        Core::DriverInfo {
            .name = fancy_name,
            .author = "DrkWithT (GitHub)",
            .version_major = 0,
            .version_minor = 7,
            .version_patch = 0
        },
        derkjs_heap_count // increase object count limit for VM if needed
    };

    std::string source_path;
    std::string_view arg_1 = argv[1];

    if (arg_1 == "-h") {
        std::println(std::cerr, "usage: ./derkjs [-h | -v | [-d | -r] <script name>]\n\t-h: show help\n\t-v: show version & author");
        return 0;
    } else if (arg_1 == "-v") {
        const auto& [app_name, author_name, major, minor, patch] = driver.get_info();
        std::println("\x1b[1;93m{}\x1b[0m\nv{}.{}.{}\tBy: {}", app_name, major, minor, patch, author_name);
        return 0;
    } else if (arg_1 == "-d") {
        source_path = argv[2];
        driver.enable_bc_dump(true);
    } else if (arg_1 == "-r") {
        source_path = argv[2];
    } else {
        std::println(std::cerr, "usage: ./derkjs [-h | -v | [-d | -r] <script name>]\n\t-h: show help\n\t-v: show version & author");
        return 1;
    }

    /// 2. Register keywords, operators, etc. for parser's lexer. This makes the lexer's configuration flexible. ///
    std::flat_map<std::string_view, TokenTag> js_lexicals;
    js_lexicals.emplace("var", TokenTag::keyword_var);
    js_lexicals.emplace("if", TokenTag::keyword_if);
    js_lexicals.emplace("else", TokenTag::keyword_else);
    js_lexicals.emplace("return", TokenTag::keyword_return);
    js_lexicals.emplace("while", TokenTag::keyword_while);
    js_lexicals.emplace("do", TokenTag::keyword_do);
    js_lexicals.emplace("for", TokenTag::keyword_for);
    js_lexicals.emplace("break", TokenTag::keyword_break);
    js_lexicals.emplace("continue", TokenTag::keyword_continue);
    js_lexicals.emplace("throw", TokenTag::keyword_throw);
    js_lexicals.emplace("try", TokenTag::keyword_try);
    js_lexicals.emplace("catch", TokenTag::keyword_catch);
    js_lexicals.emplace("finally", TokenTag::keyword_finally);
    js_lexicals.emplace("function", TokenTag::keyword_function);
    js_lexicals.emplace("prototype", TokenTag::keyword_prototype);
    js_lexicals.emplace("this", TokenTag::keyword_this);
    js_lexicals.emplace("new", TokenTag::keyword_new);
    js_lexicals.emplace("delete", TokenTag::keyword_delete);
    js_lexicals.emplace("void", TokenTag::keyword_void);
    js_lexicals.emplace("typeof", TokenTag::keyword_typeof);
    js_lexicals.emplace("instanceof", TokenTag::keyword_instanceof);
    js_lexicals.emplace("undefined", TokenTag::keyword_undefined);
    js_lexicals.emplace("null", TokenTag::keyword_null);
    js_lexicals.emplace("true", TokenTag::keyword_true);
    js_lexicals.emplace("false", TokenTag::keyword_false);
    js_lexicals.emplace("++", TokenTag::symbol_two_pluses);
    js_lexicals.emplace("--", TokenTag::symbol_two_minuses);
    js_lexicals.emplace("%", TokenTag::symbol_percent);
    js_lexicals.emplace("*", TokenTag::symbol_times);
    js_lexicals.emplace("/", TokenTag::symbol_slash);
    js_lexicals.emplace("+", TokenTag::symbol_plus);
    js_lexicals.emplace("-", TokenTag::symbol_minus);
    js_lexicals.emplace("!", TokenTag::symbol_bang);
    js_lexicals.emplace("==", TokenTag::symbol_equal);
    js_lexicals.emplace("!=", TokenTag::symbol_bang_equal);
    js_lexicals.emplace("===", TokenTag::symbol_strict_equal);
    js_lexicals.emplace("!==", TokenTag::symbol_strict_bang_equal);
    js_lexicals.emplace("<", TokenTag::symbol_less);
    js_lexicals.emplace("<=", TokenTag::symbol_less_equal);
    js_lexicals.emplace(">", TokenTag::symbol_greater);
    js_lexicals.emplace(">=", TokenTag::symbol_greater_equal);
    js_lexicals.emplace("&&", TokenTag::symbol_amps);
    js_lexicals.emplace("||", TokenTag::symbol_pipes);
    js_lexicals.emplace("=", TokenTag::symbol_assign);
    js_lexicals.emplace("%=", TokenTag::symbol_percent_assign);
    js_lexicals.emplace("*=", TokenTag::symbol_times_assign);
    js_lexicals.emplace("/=", TokenTag::symbol_slash_assign);
    js_lexicals.emplace("+=", TokenTag::symbol_plus_assign);
    js_lexicals.emplace("-=", TokenTag::symbol_minus_assign);

    std::string file_source = read_file(source_path);

    Lexer lexer {file_source, js_lexicals};
    Parser parser;

    auto ast = parser(lexer, source_path, file_source);

    return ast.has_value() ? 0 : 1;
}
