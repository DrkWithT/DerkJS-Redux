module;

#include <utility>
#include <memory>
#include <optional>
#include <variant>
#include <vector>
#include <string>
#include <stdexcept>
#include <iostream>
#include <print>
#include <format>

export module frontend.parse;

import frontend.ast;

namespace DerkJS::Frontend {
    export enum class SyntaxTag: uint8_t {
        expr_primary,
        expr_object,
        expr_lambda,
        expr_member,
        expr_new,
        expr_call,
        expr_unary,
        expr_factor,
        expr_term,
        expr_compare,
        expr_equality,
        program_top,
        stmt_var,
        stmt_if,
        stmt_return,
        stmt_while,
        stmt_function,
        stmt_expr,
        last,
    };

    constexpr std::array<std::string_view, static_cast<std::size_t>(SyntaxTag::last)> syntax_names {
        std::string_view {"expr-primary"},
        "expr-object",
        "expr-lambda", 
        "expr-member",
        "expr-new",
        "expr-call",
        "expr-unary",
        "expr-factor",
        "expr-term",
        "expr-compare",
        "expr-equality",
        "program-top",
        "stmt-var",
        "stmt-if",
        "stmt-return",
        "stmt-while",
        "stmt-function",
        "stmt-expr",
    };

    [[nodiscard]] constexpr auto syntax_tag_name(SyntaxTag tag) -> std::string_view {
        const auto tag_id = static_cast<std::size_t>(tag);
        return std::string_view {syntax_names.at(tag_id)};
    }

    export class Parser {
    private:
        Token m_previous;
        Token m_current;
        int m_error_count;
        SyntaxTag m_syntax;
        bool m_primitive_as_key;

        void report_syntax_error(const std::string& source, std::string msg, Token culprit) noexcept(false) {
            const auto [culprit_tag, culprit_start, culprit_length, culprit_line, culprit_column] = culprit;

            ++m_error_count;

            throw std::runtime_error {std::format(
                "\x1b[1;31mSyntax Error\x1b[0m \x1b[1;33m[ln {}, col {}]\x1b[0m:\n\tnote: {}\n\tculprit token: '{}'",
                culprit_line,
                culprit_column,
                msg,
                culprit.as_string(source)
            )};
        }

        [[nodiscard]] auto at_eof() const noexcept -> bool {
            return m_current.tag == TokenTag::eof;
        }

        [[nodiscard]] auto advance(Lexer& lexer, const std::string& source) -> Token {
            Token temp;

            do {
                temp = lexer(source);

                if (const auto temp_tag = temp.tag; temp_tag == TokenTag::spaces || temp_tag == TokenTag::line_comment || temp_tag == TokenTag::block_comment) {
                    continue;
                }

                break;
            } while (true);

            return temp;
        }

        void consume_any(Lexer& lexer, const std::string& source) {
            m_previous = m_current;
            m_current = advance(lexer, source);
        }

        void consume(Lexer& lexer, const std::string& source, std::same_as<TokenTag> auto first, std::same_as<TokenTag> auto ... more) {
            if (m_current.match_tag_to(first, more...) && !m_current.match_tag_to(TokenTag::unknown)) {
                m_previous = m_current;
                m_current = advance(lexer, source);
                return;
            }

            /// FIXME: The syntax tags are not properly tracked... A reversed stack is needed to track the most appropriate syntax reached.
            report_syntax_error(
                source,
                std::format("Invalid token found in {} construct.", syntax_tag_name(m_syntax)),
                m_current
            );
        }

        [[nodiscard]] auto parse_primary(Lexer& lexer, const std::string& source) -> ExprPtr {
            m_syntax = SyntaxTag::expr_primary;

            const auto current_token_tag = m_current.tag;
            Token current_token_copy = m_current;
            const auto snippet_begin = current_token_copy.start;
            const auto primary_txt_length = current_token_copy.length;

            switch (current_token_tag) {
            case TokenTag::identifier:
            case TokenTag::keyword_undefined:
            case TokenTag::keyword_null:
            case TokenTag::keyword_prototype:
            case TokenTag::keyword_this:
            case TokenTag::keyword_true:
            case TokenTag::keyword_false:
            case TokenTag::literal_int:
            case TokenTag::literal_real:
            case TokenTag::literal_string:
            case TokenTag::literal_escaped_string:
                consume_any(lexer, source);

                return std::make_unique<Expr>(
                    Primitive { .token = current_token_copy, .is_key = m_primitive_as_key },
                    0, // NOTE: `src_id` is 0 since I'll only support single-file JS programs for now.
                    snippet_begin,
                    primary_txt_length,
                    ExprNodeTag::primitive
                );
            case TokenTag::left_brace:
                return parse_object(lexer, source);
            case TokenTag::left_bracket:
                return parse_array(lexer, source);
            case TokenTag::keyword_function:
                return parse_lambda(lexer, source);
            case TokenTag::left_paren:
                {
                    consume_any(lexer, source);
                    auto enclosed_expr = parse_logical_or(lexer, source);
                    consume(lexer, source, TokenTag::right_paren);

                    return enclosed_expr;
                }
            default: break;
            }

            report_syntax_error(source, "Unexpected token in a primary expr.", m_current);

            std::unreachable();
        }

        [[nodiscard]] auto parse_field(Lexer& lexer, const std::string& source) -> ObjectField {
            consume(lexer, source, TokenTag::identifier); // TODO: add string key support for object fields!

            Token field_name = m_previous;

            consume(lexer, source, TokenTag::colon);

            return ObjectField {
                .name = field_name,
                .value = parse_logical_or(lexer, source)
            };
        }

        [[nodiscard]] auto parse_object(Lexer& lexer, const std::string& source) -> ExprPtr {
            const auto object_lexeme_begin = m_current.start;
            consume_any(lexer, source); // eat pre-checked '{' since this is only called from parse_primary()

            std::vector<ObjectField> fields;

            if (m_current.match_tag_to(TokenTag::right_brace)) {
                consume_any(lexer, source);

                return std::make_unique<Expr>(
                    ObjectLiteral {
                        .fields = std::move(fields)
                    },
                    0,
                    object_lexeme_begin,
                    m_current.start - object_lexeme_begin + 1,
                    ExprNodeTag::object_literal
                );
            }

            fields.emplace_back(parse_field(lexer, source));

            while (!at_eof()) {
                if (m_current.match_tag_to(TokenTag::right_brace)) {
                    consume_any(lexer, source);
                    break;
                }

                consume(lexer, source, TokenTag::comma);
                fields.emplace_back(parse_field(lexer, source));
            }

            return std::make_unique<Expr>(
                ObjectLiteral {
                    .fields = std::move(fields)
                },
                0,
                object_lexeme_begin,
                m_current.start - object_lexeme_begin + 1,
                ExprNodeTag::object_literal
            );
        }

        [[nodiscard]] auto parse_array(Lexer& lexer, const std::string& source) -> ExprPtr {
            // ArrayLiteral
            const auto array_lexeme_begin = m_current.start;
            consume_any(lexer, source); // eat pre-checked '[' since this is only called by parse_primary()

            std::vector<ExprPtr> temp_items;

            if (!m_current.match_tag_to(TokenTag::right_bracket)) {
                temp_items.emplace_back(parse_logical_or(lexer, source));
            }

            while (!at_eof()) {
                if (!m_current.match_tag_to(TokenTag::comma)) {
                    break;
                }

                consume_any(lexer, source);

                temp_items.emplace_back(parse_logical_or(lexer, source));
            }

            consume(lexer, source, TokenTag::right_bracket);

            return std::make_unique<Expr>(
                ArrayLiteral {
                    .items = std::move(temp_items)
                },
                0,
                array_lexeme_begin,
                m_current.start - array_lexeme_begin + 1,
                ExprNodeTag::array_literal
            );
        }

        [[nodiscard]] auto parse_param(Lexer& lexer, const std::string& source) -> Param {
            const auto snippet_begin = m_current.start;
            const auto is_rest_param = m_current.match_tag_to(TokenTag::elipses);

            if (is_rest_param) {
                consume_any(lexer, source);
            }

            consume(lexer, source, TokenTag::identifier);

            return {
                .token = m_previous,
                .is_rest = is_rest_param
            };
        }

        [[nodiscard]] auto parse_lambda(Lexer& lexer, const std::string& source) -> ExprPtr {
            m_syntax = SyntaxTag::expr_lambda;

            const auto snippet_begin = m_current.start;
            std::vector<Param> param_list;

            consume_any(lexer, source); // skip pre-checked 'function'
            consume(lexer, source, TokenTag::left_paren);

            const auto is_first_pack = m_current.match_tag_to(TokenTag::elipses);

            if (!m_current.match_tag_to(TokenTag::right_paren)) {
                param_list.emplace_back(parse_param(lexer, source));
            }

            while (!at_eof()) {
                if (!m_current.match_tag_to(TokenTag::comma)) {
                    break;
                }

                consume_any(lexer, source);
                param_list.emplace_back(parse_param(lexer, source));
            }

            consume(lexer, source, TokenTag::right_paren);

            return std::make_unique<Expr>(
                LambdaLiteral {
                    .params = std::move(param_list),
                    .body = parse_block(lexer, source)
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                ExprNodeTag::lambda_literal
            );
        }

        [[nodiscard]] auto parse_member(Lexer& lexer, const std::string& source) -> ExprPtr {
            m_syntax = SyntaxTag::expr_member;
            
            const auto snippet_begin = m_current.start;
            auto lhs_primary = parse_primary(lexer, source);
            
            m_primitive_as_key = true;

            while (!at_eof()) {
                if (const auto member_mark = m_current.tag; member_mark == TokenTag::dot) {
                    consume_any(lexer, source);
                    consume(lexer, source, TokenTag::identifier, TokenTag::keyword_prototype);

                    lhs_primary = std::make_unique<Expr>(
                        MemberAccess {
                            .target = std::move(lhs_primary),
                            .key = std::make_unique<Expr>(
                                Primitive { .token = m_previous, .is_key = true },
                                0,
                                m_previous.start,
                                m_previous.start + m_previous.length,
                                ExprNodeTag::primitive
                            ),
                            .pass_key_raw = false
                        },
                        0,
                        snippet_begin,
                        m_current.start - snippet_begin + 1,
                        ExprNodeTag::member_access
                    );
                } else if (member_mark == TokenTag::left_bracket) {
                    consume_any(lexer, source);

                    auto enclosed_expr = parse_logical_or(lexer, source);

                    consume(lexer, source, TokenTag::right_bracket);

                    lhs_primary = std::make_unique<Expr>(
                        MemberAccess {
                            .target = std::move(lhs_primary),
                            .key = std::move(enclosed_expr),
                            .pass_key_raw = true
                        },
                        0,
                        snippet_begin,
                        m_current.start - snippet_begin + 1,
                        ExprNodeTag::member_access
                    );
                } else {
                    break;
                }
            }

            m_primitive_as_key = false;

            return lhs_primary;
        }

        [[nodiscard]] auto parse_new(Lexer& lexer, const std::string& source) -> ExprPtr {
            m_syntax = SyntaxTag::expr_new;

            bool has_new = false;
            const auto snippet_begin = m_current.start;

            if (const auto leading_keyword = m_current.tag; leading_keyword == TokenTag::keyword_new) {
                consume_any(lexer, source);
                has_new = true;
            }

            auto inner_primary = parse_member(lexer, source);

            if (!has_new) {
                return inner_primary;
            }

            return std::make_unique<Expr>(
                Unary {
                    .inner = std::move(inner_primary),
                    .op = AstOp::ast_op_new
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                ExprNodeTag::unary
            );
        }

        [[nodiscard]] auto parse_call(Lexer& lexer, const std::string& source) -> ExprPtr {
            m_syntax = SyntaxTag::expr_call;

            auto callee_new_expr = parse_new(lexer, source);
            const auto snippet_begin = m_current.start;

            if (!m_current.match_tag_to(TokenTag::left_paren)) {
                return callee_new_expr;
            }

            consume_any(lexer, source);

            std::vector<ExprPtr> args;

            if (m_current.match_tag_to(TokenTag::right_paren)) {
                consume_any(lexer, source);

                return std::make_unique<Expr>(
                    Call {
                        .args = std::move(args),
                        .callee = std::move(callee_new_expr)
                    },
                    0,
                    snippet_begin,
                    m_current.start - snippet_begin + 1,
                    ExprNodeTag::call
                );
            }

            args.emplace_back(parse_logical_or(lexer, source));

            while (!at_eof()) {
                if (!m_current.match_tag_to(TokenTag::comma)) {
                    break;
                }

                consume_any(lexer, source);

                args.emplace_back(parse_logical_or(lexer, source));
            }

            consume(lexer, source, TokenTag::right_paren);

            return std::make_unique<Expr>(
                Call {
                    .args = std::move(args),
                    .callee = std::move(callee_new_expr)
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                ExprNodeTag::call
            );
        }

        [[nodiscard]] auto parse_postfix_unary(Lexer& lexer, const std::string& source) -> ExprPtr {
            m_syntax = SyntaxTag::expr_unary;

            const auto snippet_begin = m_current.start;
            auto inner_expr = parse_call(lexer, source);

            const auto postfix_unary_op = ([](TokenTag tag) noexcept -> AstOp {
                switch (tag) {
                case TokenTag::symbol_two_pluses: return AstOp::ast_op_postfix_inc;
                case TokenTag::symbol_two_minuses: return AstOp::ast_op_postfix_dec;
                default: return AstOp::ast_op_noop;
                }
            })(m_current.tag);

            if (postfix_unary_op != AstOp::ast_op_noop) {
                consume_any(lexer, source);

                return std::make_unique<Expr>(
                    Unary {
                        .inner = std::move(inner_expr),
                        .op = postfix_unary_op
                    },
                    0,
                    snippet_begin,
                    m_current.start - snippet_begin + 1,
                    ExprNodeTag::unary
                );
            }

            return inner_expr;
        }

        [[nodiscard]] auto parse_prefix_unary(Lexer& lexer, const std::string& source) -> ExprPtr {
            m_syntax = SyntaxTag::expr_unary;

            const auto snippet_begin = m_current.start;

            const auto unary_op = ([](TokenTag tag) noexcept -> AstOp {
                switch (tag) {
                case TokenTag::symbol_bang: return AstOp::ast_op_bang;
                case TokenTag::symbol_plus: return AstOp::ast_op_plus;
                case TokenTag::symbol_two_pluses: return AstOp::ast_op_prefix_inc;
                case TokenTag::symbol_two_minuses: return AstOp::ast_op_prefix_dec;
                case TokenTag::keyword_delete: return AstOp::ast_op_delete;
                case TokenTag::keyword_typeof: return AstOp::ast_op_typeof;
                case TokenTag::keyword_void: return AstOp::ast_op_void;
                default: return AstOp::ast_op_noop;
                }
            })(m_current.tag);

            if (unary_op != AstOp::ast_op_noop) {
                consume_any(lexer, source);

                return std::make_unique<Expr>(
                    Unary {
                        .inner = parse_postfix_unary(lexer, source),
                        .op = unary_op
                    },
                    0,
                    snippet_begin,
                    m_current.start - snippet_begin + 1,
                    ExprNodeTag::unary
                );
            }

            return parse_postfix_unary(lexer, source);
        }

        [[nodiscard]] auto parse_factor(Lexer& lexer, const std::string& source) -> ExprPtr {
            m_syntax = SyntaxTag::expr_factor;

            const auto snippet_begin = m_current.start;
            auto lhs = parse_prefix_unary(lexer, source);

            while (!at_eof()) {
                if (!m_current.match_tag_to(TokenTag::symbol_percent, TokenTag::symbol_times, TokenTag::symbol_slash)) {
                    break;
                }

                auto factor_op = ([](TokenTag tag) noexcept -> AstOp {
                    switch (tag) {
                    case TokenTag::symbol_percent: return AstOp::ast_op_percent;
                    case TokenTag::symbol_times: return AstOp::ast_op_times;
                    case TokenTag::symbol_slash: default: return AstOp::ast_op_slash;
                    }
                })(m_current.tag);

                consume_any(lexer, source);

                lhs = std::make_unique<Expr>(
                    Binary {
                        .lhs = std::move(lhs),
                        .rhs = parse_prefix_unary(lexer, source),
                        .op = factor_op
                    },
                    0,
                    snippet_begin,
                    m_current.start - snippet_begin + 1,
                    ExprNodeTag::binary
                );
            }

            return lhs;
        }

        [[nodiscard]] auto parse_term(Lexer& lexer, const std::string& source) -> ExprPtr {
            m_syntax = SyntaxTag::expr_term;

            const auto snippet_begin = m_current.start;
            auto lhs = parse_factor(lexer, source);

            while (!at_eof()) {
                if (!m_current.match_tag_to(TokenTag::symbol_plus, TokenTag::symbol_minus)) {
                    break;
                }

                const auto term_op = (m_current.tag == TokenTag::symbol_plus)
                    ? AstOp::ast_op_plus
                    : AstOp::ast_op_minus;

                consume_any(lexer, source);

                lhs = std::make_unique<Expr>(
                    Binary {
                        .lhs = std::move(lhs),
                        .rhs = parse_factor(lexer, source),
                        .op = term_op
                    },
                    0,
                    snippet_begin,
                    m_current.start - snippet_begin + 1,
                    ExprNodeTag::binary
                );
            }

            return lhs;
        }

        [[nodiscard]] auto parse_compare(Lexer& lexer, const std::string& source) -> ExprPtr {
            m_syntax = SyntaxTag::expr_compare;

            const auto snippet_begin = m_current.start;
            auto lhs = parse_term(lexer, source);

            while (!at_eof()) {
                if (!m_current.match_tag_to(TokenTag::symbol_less, TokenTag::symbol_less_equal, TokenTag::symbol_greater, TokenTag::symbol_greater_equal, TokenTag::keyword_instanceof)) {
                    break;
                }

                const auto compare_op = ([](TokenTag tag) noexcept -> AstOp {
                    switch (tag) {
                    case TokenTag::symbol_less: return AstOp::ast_op_less;
                    case TokenTag::symbol_less_equal: return AstOp::ast_op_less_equal;
                    case TokenTag::symbol_greater: return AstOp::ast_op_greater;
                    case TokenTag::symbol_greater_equal: return AstOp::ast_op_greater_equal;
                    case TokenTag::keyword_instanceof: default: return AstOp::ast_op_instance_of;
                    }
                })(m_current.tag);

                consume_any(lexer, source);

                lhs = std::make_unique<Expr>(
                    Binary {
                        .lhs = std::move(lhs),
                        .rhs = parse_term(lexer, source),
                        .op = compare_op
                    },
                    0,
                    snippet_begin,
                    m_current.start - snippet_begin + 1,
                    ExprNodeTag::binary
                );
            }

            return lhs;
        }

        [[nodiscard]] auto parse_equality(Lexer& lexer, const std::string& source) -> ExprPtr {
            m_syntax = SyntaxTag::expr_equality;

            const auto snippet_begin = m_current.start;
            auto lhs = parse_compare(lexer, source);

            while (!at_eof()) {
                if (!m_current.match_tag_to(TokenTag::symbol_equal, TokenTag::symbol_bang_equal, TokenTag::symbol_strict_equal, TokenTag::symbol_strict_bang_equal)) {
                    break;
                }

                const auto compare_op = ([](TokenTag tag) noexcept -> AstOp {
                    switch (tag) {
                    case TokenTag::symbol_equal: return AstOp::ast_op_equal;
                    case TokenTag::symbol_bang_equal: return AstOp::ast_op_bang_equal;
                    case TokenTag::symbol_strict_equal: return AstOp::ast_op_strict_equal;
                    case TokenTag::symbol_strict_bang_equal: default: return AstOp::ast_op_strict_bang_equal;
                    }
                })(m_current.tag);

                consume_any(lexer, source);

                lhs = std::make_unique<Expr>(
                    Binary {
                        .lhs = std::move(lhs),
                        .rhs = parse_compare(lexer, source),
                        .op = compare_op
                    },
                    0,
                    snippet_begin,
                    m_current.start - snippet_begin + 1,
                    ExprNodeTag::binary
                );
            }

            return lhs;
        }

        [[nodiscard]] auto parse_logical_and(Lexer& lexer, const std::string& source) -> ExprPtr {
            const auto snippet_begin = m_current.start;
            auto and_lhs = parse_equality(lexer, source);

            while (!at_eof()) {
                if (!m_current.match_tag_to(TokenTag::symbol_amps)) {
                    break;
                }

                consume_any(lexer, source);

                and_lhs = std::make_unique<Expr>(
                    Binary {
                        .lhs = std::move(and_lhs),
                        .rhs = parse_equality(lexer, source),
                        .op = AstOp::ast_op_and
                    },
                    0,
                    snippet_begin,
                    m_current.start - snippet_begin + 1,
                    ExprNodeTag::binary
                );
            }

            return and_lhs;
        }

        [[nodiscard]] auto parse_logical_or(Lexer& lexer, const std::string& source) -> ExprPtr {
            const auto snippet_begin = m_current.start;
            auto or_lhs = parse_logical_and(lexer, source);

            while (!at_eof()) {
                if (!m_current.match_tag_to(TokenTag::symbol_pipes)) {
                    break;
                }

                consume_any(lexer, source);

                or_lhs = std::make_unique<Expr>(
                    Binary {
                        .lhs = std::move(or_lhs),
                        .rhs = parse_logical_and(lexer, source),
                        .op = AstOp::ast_op_or
                    },
                    0,
                    snippet_begin,
                    m_current.start - snippet_begin + 1,
                    ExprNodeTag::binary
                );
            }

            return or_lhs;
        }

        [[nodiscard]] auto parse_stmt(Lexer& lexer, const std::string& source) -> StmtPtr {
            if (const auto stmt_begin = m_current.tag; stmt_begin == TokenTag::keyword_var) {
                return parse_variable(lexer, source);
            } else if (stmt_begin == TokenTag::keyword_if) {
                return parse_if(lexer, source);
            } else if (stmt_begin == TokenTag::keyword_return) {
                return parse_return(lexer, source);
            } else if (stmt_begin == TokenTag::keyword_while) {
                return parse_while(lexer, source);
            } else if (stmt_begin == TokenTag::keyword_do) {
                return parse_do_while(lexer, source);
            } else if (stmt_begin == TokenTag::keyword_for) {
                return parse_for_stepped(lexer, source);
            } else if (stmt_begin == TokenTag::keyword_break) {
                return parse_break(lexer, source);
            } else if (stmt_begin == TokenTag::keyword_continue) {
                return parse_continue(lexer, source);
            } else if (stmt_begin == TokenTag::keyword_throw) {
                return parse_throw(lexer, source);
            } else if (stmt_begin == TokenTag::keyword_try) {
                return parse_try_catch(lexer, source);
            } else if (stmt_begin == TokenTag::keyword_function) {
                return parse_function(lexer, source);
            } else if (stmt_begin == TokenTag::left_brace) {
                return parse_block(lexer, source);
            } else if (stmt_begin == TokenTag::semicolon) {
                //? NOTE: Handle blank statements: no AST node -> no bytecode
                consume_any(lexer, source);
                return {};
            } else {
                return parse_expr_stmt(lexer, source);
            }
        }

        [[nodiscard]] auto parse_var_decl(Lexer& lexer, const std::string& source) -> VarDecl {
            const auto snippet_begin = m_current.start;

            consume(lexer, source, TokenTag::identifier);

            Token name_token = m_previous;

            /// NOTE: handle other case of `var x;`... so this example would make `var x = undefined;`
            if (!m_current.match_tag_to(TokenTag::symbol_assign)) {
                return VarDecl {
                    .name = name_token,
                    .rhs = std::make_unique<Expr>(
                        Primitive {
                            .token = Token {TokenTag::keyword_undefined, 0, 0, name_token.line, name_token.column + name_token.length},
                            .is_key = false
                        },
                        0,
                        snippet_begin,
                        snippet_begin,
                        ExprNodeTag::primitive
                    )
                };
            }

            consume_any(lexer, source);

            return VarDecl {
                .name = name_token,
                .rhs = parse_logical_or(lexer, source)
            };
        }

        [[nodiscard]] auto parse_variable(Lexer& lexer, const std::string& source) -> StmtPtr {
            m_syntax = SyntaxTag::stmt_var;

            const auto snippet_begin = m_current.start;
            consume_any(lexer, source); // skip 'var'

            std::vector<VarDecl> vars;

            vars.emplace_back(parse_var_decl(lexer, source));

            while (!at_eof()) {
                if (!m_current.match_tag_to(TokenTag::comma)) {
                    break;
                }

                consume_any(lexer, source);

                vars.emplace_back(parse_var_decl(lexer, source));
            }

            consume(lexer, source, TokenTag::semicolon);

            return std::make_unique<Stmt>(
                Variables {
                    .vars = std::move(vars)
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_variables
            );
        }

        [[nodiscard]] auto parse_if(Lexer& lexer, const std::string& source) -> StmtPtr {
            m_syntax = SyntaxTag::stmt_if;

            const auto snippet_begin = m_current.start;

            consume_any(lexer, source); // skip 'if'
            consume(lexer, source, TokenTag::left_paren);

            auto condition_expr = parse_logical_or(lexer, source);

            consume(lexer, source, TokenTag::right_paren);

            auto truthy_stmt = parse_stmt(lexer, source);

            std::unique_ptr<Stmt> falsy_stmt;

            if (const auto current_token_tag = m_current.tag; current_token_tag == TokenTag::keyword_else) {
                consume_any(lexer, source);
                falsy_stmt = parse_stmt(lexer, source);
            }

            return std::make_unique<Stmt>(
                If {
                    .check = std::move(condition_expr),
                    .body_true = std::move(truthy_stmt),
                    .body_false = std::move(falsy_stmt)
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_if
            );
        }

        [[nodiscard]] auto parse_return(Lexer& lexer, const std::string& source) -> StmtPtr {
            m_syntax = SyntaxTag::stmt_return;

            const auto snippet_begin = m_current.start;

            consume_any(lexer, source); // skip 'return'

            ExprPtr result_expr;

            if (m_current.tag != TokenTag::semicolon) {
                result_expr = parse_logical_or(lexer, source);
            } else {
                result_expr = std::make_unique<Expr>(
                    Primitive {
                        .token = Token {TokenTag::keyword_undefined, 0, 0, m_previous.line, m_previous.column + m_previous.length},
                        .is_key = false
                    },
                    0,
                    snippet_begin,
                    snippet_begin,
                    ExprNodeTag::primitive
                );
            }

            consume(lexer, source, TokenTag::semicolon);

            return std::make_unique<Stmt>(
                Return {
                    .result = std::move(result_expr)
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_return
            );
        }

        [[nodiscard]] auto parse_while(Lexer& lexer, const std::string& source) -> StmtPtr {
            m_syntax = SyntaxTag::stmt_while;

            const auto snippet_begin = m_current.start;

            consume_any(lexer, source); // skip pre-checked 'while'
            consume(lexer, source, TokenTag::left_paren);

            auto loop_check_expr = parse_logical_or(lexer, source);

            consume(lexer, source, TokenTag::right_paren);

            auto loop_stmt = parse_stmt(lexer, source);

            return std::make_unique<Stmt>(
                While {
                    .check = std::move(loop_check_expr),
                    .body = std::move(loop_stmt),
                    .has_do = false
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_while
            );
        }

        [[nodiscard]] auto parse_do_while(Lexer& lexer, const std::string& source) -> StmtPtr {
            m_syntax = SyntaxTag::stmt_while;

            const auto snippet_begin = m_current.start;

            consume_any(lexer, source); // skip pre-checked 'do'

            auto loop_stmt = parse_stmt(lexer, source);

            consume(lexer, source, TokenTag::keyword_while);
            consume(lexer, source, TokenTag::left_paren);

            auto loop_check_expr = parse_logical_or(lexer, source);

            consume(lexer, source, TokenTag::right_paren);
            consume(lexer, source, TokenTag::semicolon);

            return std::make_unique<Stmt>(
                While {
                    .check = std::move(loop_check_expr),
                    .body = std::move(loop_stmt),
                    .has_do = true
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_while
            );
        }

        [[nodiscard]] auto parse_for_stepped(Lexer& lexer, const std::string& source) -> StmtPtr {
            const auto snippet_begin = m_current.start;

            consume_any(lexer, source); // skip 'for'
            consume(lexer, source, TokenTag::left_paren);

            std::variant<StmtPtr, ExprPtr> init_part;

            if (m_current.match_tag_to(TokenTag::semicolon)) {
                // skip optional init-for here...
            } else if (m_current.match_tag_to(TokenTag::keyword_var)) {
                init_part = parse_variable(lexer, source);
            } else {
                init_part = parse_compare(lexer, source);
                consume(lexer, source, TokenTag::semicolon);
            }

            ExprPtr check_expr;

            if (!m_current.match_tag_to(TokenTag::semicolon)) {
                check_expr = parse_compare(lexer, source);
            }

            consume(lexer, source, TokenTag::semicolon);

            ExprPtr update_expr;

            if (!m_current.match_tag_to(TokenTag::right_paren)) {
                update_expr = parse_compare(lexer, source);
            }

            consume(lexer, source, TokenTag::right_paren);

            StmtPtr body_stmt = parse_stmt(lexer, source);

            return std::make_unique<Stmt>(
                ForStepped {
                    .init = std::move(init_part),
                    .check = std::move(check_expr),
                    .update = std::move(update_expr),
                    .stmt = std::move(body_stmt)
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_for_stepped
            );
        }

        [[nodiscard]] auto parse_break(Lexer& lexer, const std::string& source) -> StmtPtr {
            const auto snippet_begin = m_current.start;

            consume_any(lexer, source);
            consume(lexer, source, TokenTag::semicolon);

            return std::make_unique<Stmt>(
                Break {},
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_break
            );
        }

        [[nodiscard]] auto parse_continue(Lexer& lexer, const std::string& source) -> StmtPtr {
            const auto snippet_begin = m_current.start;

            consume_any(lexer, source);
            consume(lexer, source, TokenTag::semicolon);

            return std::make_unique<Stmt>(
                Continue {},
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_continue
            );
        }

        [[nodiscard]] auto parse_throw(Lexer& lexer, const std::string& source) -> StmtPtr {
            const auto snippet_begin = m_current.start;
            consume_any(lexer, source); // skip 'throw'

            auto throwable_expr = parse_logical_or(lexer, source);

            consume(lexer, source, TokenTag::semicolon);

            return std::make_unique<Stmt>(
                Throw {
                    .error_expr = std::move(throwable_expr)
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_throw
            );
        }

        [[nodiscard]] auto parse_try_catch(Lexer& lexer, const std::string& source) -> StmtPtr {
            const auto snippet_begin = m_current.start;
            consume_any(lexer, source); // skip 'try'

            auto block_try = parse_block(lexer, source);

            consume(lexer, source, TokenTag::keyword_catch);
            consume(lexer, source, TokenTag::left_paren);

            consume(lexer, source, TokenTag::identifier);
            auto error_name_token = m_previous;

            consume(lexer, source, TokenTag::right_paren);

            auto block_catch = parse_block(lexer, source);

            StmtPtr block_finally;

            if (m_current.match_tag_to(TokenTag::keyword_finally)) {
                consume_any(lexer, source);

                block_finally = parse_block(lexer, source);
            }

            return std::make_unique<Stmt>(
                TryCatch {
                    .error_name = error_name_token,
                    .body_try = std::move(block_try),
                    .body_catch = std::move(block_catch),
                    .body_finally = std::move(block_finally)
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_try_catch
            );
        }

        [[nodiscard]] auto parse_function(Lexer& lexer, const std::string& source) -> StmtPtr {
            m_syntax = SyntaxTag::stmt_function;

            const auto snippet_begin = m_current.start;

            consume_any(lexer, source); // skip pre-checked 'function'
            consume(lexer, source, TokenTag::identifier);

            Token name_token = m_previous;

            consume(lexer, source, TokenTag::left_paren);

            std::vector<Param> params;

            if (!m_current.match_tag_to(TokenTag::right_paren)) {
                params.emplace_back(parse_param(lexer, source));
            }

            while (!at_eof()) {
                if (!m_current.match_tag_to(TokenTag::comma)) {
                    break;
                }

                consume_any(lexer, source); // pass ',' before another parameter name...
                params.emplace_back(parse_param(lexer, source));
            }

            consume(lexer, source, TokenTag::right_paren);

            /// NOTE: Treat function <name>(args...) {...} as var name = function(args...) {...} here.
            std::vector<VarDecl> hidden_lambda_var_decl;
            hidden_lambda_var_decl.emplace_back(VarDecl {
                .name = name_token,
                .rhs = std::make_unique<Expr>(
                    LambdaLiteral {
                        .params = std::move(params),
                        .body = parse_block(lexer, source)
                    },
                    0,
                    snippet_begin,
                    m_current.start - snippet_begin + 1,
                    ExprNodeTag::lambda_literal
                )
            });

            return std::make_unique<Stmt>(
                Variables {
                    .vars = std::move(hidden_lambda_var_decl)
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_variables
            );
        }

        [[nodiscard]] auto parse_block(Lexer& lexer, const std::string& source) -> StmtPtr {
            const auto snippet_begin = m_current.start;
            std::vector<StmtPtr> stmts;

            consume(lexer, source, TokenTag::left_brace);

            while (!at_eof()) {
                stmts.emplace_back(parse_stmt(lexer, source));

                if (m_current.match_tag_to(TokenTag::right_brace)) {
                    consume_any(lexer, source);
                    break;
                }
            }

            return std::make_unique<Stmt>(
                Block {
                    .items = std::move(stmts)
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_block
            );
        }

        [[nodiscard]] auto parse_expr_stmt(Lexer& lexer, const std::string& source) -> StmtPtr {
            m_syntax = SyntaxTag::stmt_expr;

            const auto snippet_begin = m_current.start;
            auto lhs_expr = parse_prefix_unary(lexer, source);

            if (!m_current.match_tag_to(TokenTag::symbol_assign)) {
                consume(lexer, source, TokenTag::semicolon);

                return std::make_unique<Stmt>(
                    ExprStmt {
                        .expr = std::move(lhs_expr),
                    },
                    0,
                    snippet_begin,
                    m_current.start - snippet_begin + 1,
                    StmtNodeTag::stmt_expr_stmt
                );
            }

            consume_any(lexer, source);

            auto rhs = parse_logical_or(lexer, source);

            consume(lexer, source, TokenTag::semicolon);

            return std::make_unique<Stmt>(
                ExprStmt {
                    .expr = std::make_unique<Expr>(Expr {
                        Assign {
                            .lhs = std::move(lhs_expr),
                            .rhs = std::move(rhs)
                        },
                        0,
                        snippet_begin,
                        m_current.start - snippet_begin + 1,
                        ExprNodeTag::assign
                    }),
                },
                0,
                snippet_begin,
                m_current.start - snippet_begin + 1,
                StmtNodeTag::stmt_expr_stmt
            );
        }

        /// NOTE: this reset method exists because the parser should be reused across multiple sources for efficiency's sake & supporting modular programs later.
        void reset(Lexer& lexer, const std::string& source) {
            m_previous = Token {};
            m_current = advance(lexer, source);
            m_error_count = 0;
            m_syntax = SyntaxTag::program_top;
            m_primitive_as_key = false;
        }

    public:
        Parser() noexcept
        : m_previous {}, m_current {}, m_error_count {0}, m_syntax {SyntaxTag::program_top}, m_primitive_as_key {false} {}


        /// TODO: add source mapping IDs here when requires are added.
        [[nodiscard]] auto operator()(Lexer& lexer, std::string file_name, const std::string& source) -> std::optional<ASTUnit> {
            reset(lexer, source);

            std::vector<StmtPtr> translation_unit_stmts;

            try {
                while (!at_eof()) {
                    translation_unit_stmts.emplace_back(parse_stmt(lexer, source));
                }
            } catch (const std::runtime_error& parse_err) {
                std::println(std::cerr, "{}", parse_err.what());
            }

            if (m_error_count > 0) {
                return {};
            }

            ASTUnit translation_unit;

            for (auto& stmt_ptr : translation_unit_stmts) {
                translation_unit.emplace_back(ASTUnit::value_type {
                    .source_filename = file_name,
                    .decl = std::move(stmt_ptr),
                    .src_id = 0,
                });
            }

            return translation_unit;
        }
    };
}
