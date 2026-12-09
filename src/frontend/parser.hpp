#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "../core/error.hpp"
#include "../core/token.hpp"
#include "../core/types.hpp"

namespace parser_mod {

    /*
        The parser only builds lines. It does not look at keywords, targets or operands (that is the classifier's job), so it can
        only fail on the shape of a line: a ':' that does not end a label, a label that is not at the start of the line, ...
        One error per line at most, after an error the rest of the line is skipped up to its NewLineToken.
        A line that contains an UnknownToken is skipped without a second report, the lexer already reported it.
    */

    // the punctuator that ends a label definition ("name:"), the only place the assembler refers to it
    inline constexpr std::string_view SYMBOL_DEF = ":";

    struct RawLabel {
        std::string name;
        types_mod::FileLoc loc;
    };

    struct RawLine {
        types_mod::FileLoc loc;                 // location of the first thing on the line (label or token)
        std::vector<RawLabel> labels;           // "a: b: add r0, r1, r2" has two, in source order
        std::vector<token_mod::Token> tokens;   // everything after the labels, without NewLine and EOF tokens
    };

    // Lines that have neither a label nor a token (blank or comment only) are dropped.
    // Errors go to the log (ParserError), the caller checks errors.has_errors() afterwards and stops the pipeline.
    std::vector<RawLine> parse(const std::vector<token_mod::Token>& tokens, error_mod::ErrorLog& errors);

}