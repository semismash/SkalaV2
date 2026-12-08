#pragma once

#include "types.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace error_mod {

    enum class LexerError {
        UnknownError,
        IdentifierError,
        PrefixedError,
        NumLiteralError,
        StrLiteralError,
        PunctuatorError,
    };

    enum class ParserError {
        UnknownError,
        PlaceholderError,
    };

    enum class ClassifierError {
        UnknownError,
        PlaceholderError,
    };

    enum class SemanticError {
        UnknownError,
        PlaceholderError,
    };

    enum class ExpanderError {
        UnknownError,
        PlaceholderError,
    };

    enum class LayoutError {
        UnknownError,
        LinkerError,
        PlaceholderError,
    };

    enum class EncodingError {
        UnknownError,
        PlaceholderError,
    };

    enum class MiscError {
        UnknownError,
        TargetFileError,
        PlaceholderError,
    };

    using AssemblerError = 
    std::variant<
        LexerError,
        ParserError,
        ClassifierError,
        SemanticError,
        ExpanderError,
        LayoutError,
        EncodingError,
        MiscError
    >;

    class Error {
    private:
        AssemblerError err_type;
        std::optional<types_mod::FileLoc> file_loc;   // optional, because an error may not have an explicit file source
        static constexpr uint8_t MAX_FWD_FILE_REF_LIMIT = 25;    // from the error pos in file loc, error will display max 25 characters in the same line after that for reference
        static constexpr uint8_t MAX_BWD_FILE_REF_LIMIT = 25;    // same as above, but before the pos
    public:
        Error(AssemblerError err_type, types_mod::FileLoc file_loc);
        std::string_view fmt_err() const;
        std::string fmt_err_msg(
            std::ifstream& src,
            uint8_t max_fwd_ref = MAX_FWD_FILE_REF_LIMIT, 
            uint8_t max_bwd_ref = MAX_BWD_FILE_REF_LIMIT
        ) const;
    };

    class ErrorLog {
    private:
        std::vector<Error> error_log;
    public:
        ErrorLog() = default;
        void print_err_at_pos(size_t pos) const;
        void print_errs() const;
        void write_errs_to_log(std::ofstream& dest) const;
    };

}