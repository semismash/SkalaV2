#pragma once

#include "types.hpp"
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <optional>
#include <string>
#include <variant>
#include <vector>
namespace error_mod {

    enum class LexerError {

    };

    enum class ParserError {

    };

    enum class ClassifierError {

    };

    enum class SemanticError {

    };

    enum class ExpanderError {

    };

    enum class LayoutError {

    };

    enum class EncodingError {

    };

    enum class MiscError {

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

    struct Error {
        AssemblerError err_type;
        std::optional<types_mod::FileLoc> err_origin;   // optional, because an error may not have an explicit file source
        Error(AssemblerError err_type, types_mod::FileLoc err_origin);
    };

    class ErrorItem {
    private:
        std::string err_msg;
        std::optional<types_mod::FileLoc> file_loc; // optional, because an error may not have an explicit file source
        static constexpr uint8_t MAX_FWD_FILE_REF_LIMIT = 25;    // from the error pos in file loc, error will display max 25 characters in the same line after that for reference
        static constexpr uint8_t MAX_BWD_FILE_REF_LIMIT = 25;    // same as above, but before the pos
    public:
        ErrorItem(std::string err_msg, std::optional<types_mod::FileLoc> file_loc);
        std::string fmt_err(size_t pos, 
            uint8_t max_fwd_ref = MAX_FWD_FILE_REF_LIMIT, 
            uint8_t max_bwd_ref = MAX_BWD_FILE_REF_LIMIT
        ) const;
    };

    class ErrorLog {
    private:
        std::vector<ErrorItem> error_log;
    public:
        void print_err_at_pos(size_t pos) const;
        void print_errs() const;
        void write_errs_to_log(std::ofstream& dest) const;
    };

}