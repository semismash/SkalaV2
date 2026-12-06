#pragma once

#include <cstddef>
#include <cstdint> // NEW: for the TokenError underlying type
#include <optional> // NEW: for UnknownToken::character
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

    enum class TokenError : uint8_t { InvalidCharacter, UnterminatedString, BadNumberLiteral };
    struct UnknownToken {
        TokenError error;
        std::optional<char> character; // only set when error == InvalidCharacter, the offending byte
    };

    using TokenHolder = 
    std::variant<
        IdentifierToken,
        PrefixedToken, 
        NumLiteralToken, 
        StrLiteralToken, 
        PunctuatorToken, 
        NewLineToken, 
        EOFToken, 
        UnknownToken
    >;

    struct Token {
        TokenHolder content;
        types_mod::FileLoc loc;
    };

}