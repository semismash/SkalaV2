#pragma once

#include <cstddef>
#include <string>
#include <variant>

#include "types.hpp"

namespace token_mod {

    struct IdentifierToken { std::string val; };
    struct PrefixedToken { std::string prefix; std::string val; };
    struct NumLiteralToken { std::size_t val; };
    struct StrLiteralToken { std::string val; };
    struct PunctuatorToken { std::string val; };
    struct NewLineToken { };
    struct EOFToken { };
    struct UnknownToken { };

    using TokenHolder = std::variant<
        IdentifierToken,
        PrefixedToken, 
        NumLiteralToken, 
        StrLiteralToken, 
        PunctuatorToken, 
        NewLineToken, 
        EOFToken, 
        UnknownToken
    >;

    class Token {
        TokenHolder content;
        types_mod::FileLoc loc;
    };

}