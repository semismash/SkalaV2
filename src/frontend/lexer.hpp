#pragma once

#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

#include "../core/error.hpp"
#include "../core/target.hpp"
#include "../core/token.hpp"

namespace lexer_mod {

    /*
        Turns one source file into tokens. Everything ISA specific comes from the target: the lexer asks it which prefix characters exist
        (the prefixes of its keyword list, e.g. '@', '$', '#', '.' on MDA), it never hard codes them.

        Rules:
        - an identifier is [A-Za-z_][A-Za-z0-9_]*
        - a prefix character directly followed by an identifier start is ONE PrefixedToken ("@na", "$mv", "#TMR", ".text"),
          a prefix character followed by anything else is a PunctuatorToken ("#17" is '#' then 17)
        - numbers are decimal, 0x hex or 0b binary. A '-' directly followed by a digit is folded into the number ("-4").
          Decimal literals above INT64_MAX are an error, hex and binary literals may use all 64 bits (0xFFFFFFFFFFFFFFFF is -1)
        - comments (see below) are dropped, each line ends with a NewLineToken, the stream ends with one EOFToken
        - anything that matches none of the above becomes an UnknownToken, ONE error is reported per line, and the rest of that line
          is skipped up to its NewLineToken (so a line with an error never produces more tokens after the UnknownToken)
    */

    // single character punctuators the lexer recognizes on its own (prefix characters of the target are added to these at run time)
    inline constexpr std::string_view PUNCTUATORS = ",():[]{}+-*/%|&^~<>=!";

    /*
        Comment markers, defaults of the lexer. Nothing about them is hard coded in the lexing code, only these constants are read,
        so a target can override them later (an empty COMMENT_SL_BEGIN / an empty COMMENT_ML_BEGIN disables that kind of comment).
        - single line: from any COMMENT_SL_BEGIN marker to the end of the line. It is a list because MDA accepts both ';' and '//'.
        - multi line: from COMMENT_ML_BEGIN up to and including COMMENT_ML_END, may span lines (an unterminated one is an error).
    */
    inline constexpr std::array<std::string_view, 2> COMMENT_SL_BEGIN = {"//", ";"};
    inline constexpr std::string_view COMMENT_ML_BEGIN = "/*";
    inline constexpr std::string_view COMMENT_ML_END = "*/";

    // Lexer errors go to the log (LexerError), the returned vector is always complete (UnknownTokens stay in it).
    // The caller checks errors.has_errors() afterwards and stops the pipeline.
    std::vector<token_mod::Token> lex(
        std::string_view source,
        std::size_t file_id,
        const target_mod::Target& target,
        error_mod::ErrorLog& errors
    );

}