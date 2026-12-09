#pragma once

#include <iosfwd>
#include <vector>

#include "../frontend/parser.hpp"
#include "ast.hpp"
#include "ir.hpp"
#include "target.hpp"
#include "token.hpp"

namespace debug_mod {

    /*
        One dump function per stage output, all of them write linearly to the given stream (std::cout, a file, or an
        std::ostringstream in tests). They only read, they never change anything and nothing in the assembler depends on them.
        With a target given, ids are printed as names (mnemonic, field, directive) next to the number, without one only numbers.
    */

    void dump_tokens(std::ostream& out, const std::vector<token_mod::Token>& tokens);
    void dump_raw_lines(std::ostream& out, const std::vector<parser_mod::RawLine>& lines);
    void dump_ast(std::ostream& out, const ast_mod::AST& ast, const target_mod::Target* target = nullptr);
    void dump_ir(std::ostream& out, const ir_mod::IR& ir, const target_mod::Target* target = nullptr);

}