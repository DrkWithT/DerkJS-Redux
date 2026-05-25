#include <string>
#include <string_view>
#include <flat_map>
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

    if (argc < 2 || argc > 3) {
        std::println(std::cerr, "usage: ./derkjs [-v | [-d | -r] <script name>]");
        return 1;
    }

    std::string source_path;
    std::string_view arg_1 = argv[1];

    if (arg_1 == "-h") {
        std::println(std::cerr, "usage: ./derkjs [-h | -v | [-d | -r] <script name>]\n\t-h: show help\n\t-v: show version & author");
        return 0;
    } else if (arg_1 == "-v") {
        std::println("\x1b[1;93m{}\x1b[0m\nv{}.{}.{}\tBy: {}", fancy_name, 0, 7, 0, "DrkWithT");
        return 0;
    } else if (arg_1 == "-d") {
        source_path = argv[2];
        // driver.enable_bc_dump(true);
    } else if (arg_1 == "-r") {
        source_path = argv[2];
    } else {
        std::println(std::cerr, "usage: ./derkjs [-h | -v | [-d | -r] <script name>]\n\t-h: show help\n\t-v: show version & author");
        return 1;
    }

    /// 2. Register keywords, operators, etc. for parser's lexer. This makes the lexer's configuration flexible. ///
    std::flat_map<std::string_view, Frontend::Frontend::TokenTag> js_lexicals;
    js_lexicals.emplace("var", Frontend::TokenTag::keyword_var);
    js_lexicals.emplace("if", Frontend::TokenTag::keyword_if);
    js_lexicals.emplace("else", Frontend::TokenTag::keyword_else);
    js_lexicals.emplace("return", Frontend::TokenTag::keyword_return);
    js_lexicals.emplace("while", Frontend::TokenTag::keyword_while);
    js_lexicals.emplace("do", Frontend::TokenTag::keyword_do);
    js_lexicals.emplace("for", Frontend::TokenTag::keyword_for);
    js_lexicals.emplace("break", Frontend::TokenTag::keyword_break);
    js_lexicals.emplace("continue", Frontend::TokenTag::keyword_continue);
    js_lexicals.emplace("throw", Frontend::TokenTag::keyword_throw);
    js_lexicals.emplace("try", Frontend::TokenTag::keyword_try);
    js_lexicals.emplace("catch", Frontend::TokenTag::keyword_catch);
    js_lexicals.emplace("finally", Frontend::TokenTag::keyword_finally);
    js_lexicals.emplace("function", Frontend::TokenTag::keyword_function);
    js_lexicals.emplace("prototype", Frontend::TokenTag::keyword_prototype);
    js_lexicals.emplace("this", Frontend::TokenTag::keyword_this);
    js_lexicals.emplace("new", Frontend::TokenTag::keyword_new);
    js_lexicals.emplace("delete", Frontend::TokenTag::keyword_delete);
    js_lexicals.emplace("void", Frontend::TokenTag::keyword_void);
    js_lexicals.emplace("typeof", Frontend::TokenTag::keyword_typeof);
    js_lexicals.emplace("instanceof", Frontend::TokenTag::keyword_instanceof);
    js_lexicals.emplace("undefined", Frontend::TokenTag::keyword_undefined);
    js_lexicals.emplace("null", Frontend::TokenTag::keyword_null);
    js_lexicals.emplace("true", Frontend::TokenTag::keyword_true);
    js_lexicals.emplace("false", Frontend::TokenTag::keyword_false);
    js_lexicals.emplace("++", Frontend::TokenTag::symbol_two_pluses);
    js_lexicals.emplace("--", Frontend::TokenTag::symbol_two_minuses);
    js_lexicals.emplace("%", Frontend::TokenTag::symbol_percent);
    js_lexicals.emplace("*", Frontend::TokenTag::symbol_times);
    js_lexicals.emplace("/", Frontend::TokenTag::symbol_slash);
    js_lexicals.emplace("+", Frontend::TokenTag::symbol_plus);
    js_lexicals.emplace("-", Frontend::TokenTag::symbol_minus);
    js_lexicals.emplace("!", Frontend::TokenTag::symbol_bang);
    js_lexicals.emplace("==", Frontend::TokenTag::symbol_equal);
    js_lexicals.emplace("!=", Frontend::TokenTag::symbol_bang_equal);
    js_lexicals.emplace("===", Frontend::TokenTag::symbol_strict_equal);
    js_lexicals.emplace("!==", Frontend::TokenTag::symbol_strict_bang_equal);
    js_lexicals.emplace("<", Frontend::TokenTag::symbol_less);
    js_lexicals.emplace("<=", Frontend::TokenTag::symbol_less_equal);
    js_lexicals.emplace(">", Frontend::TokenTag::symbol_greater);
    js_lexicals.emplace(">=", Frontend::TokenTag::symbol_greater_equal);
    js_lexicals.emplace("&&", Frontend::TokenTag::symbol_amps);
    js_lexicals.emplace("||", Frontend::TokenTag::symbol_pipes);
    js_lexicals.emplace("=", Frontend::TokenTag::symbol_assign);
    js_lexicals.emplace("%=", Frontend::TokenTag::symbol_percent_assign);
    js_lexicals.emplace("*=", Frontend::TokenTag::symbol_times_assign);
    js_lexicals.emplace("/=", Frontend::TokenTag::symbol_slash_assign);
    js_lexicals.emplace("+=", Frontend::TokenTag::symbol_plus_assign);
    js_lexicals.emplace("-=", Frontend::TokenTag::symbol_minus_assign);

    std::string file_source = read_file(source_path);

    Frontend::Lexer lexer {file_source, js_lexicals};
    Frontend::Parser parser;

    auto ast = parser(lexer, source_path, file_source);

    return ast.has_value() ? 0 : 1;
}
