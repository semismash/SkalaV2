#include "error.hpp"
#include "../utils/panic.hpp"
#include "../utils/overload.hpp"
#include "types.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <ios>
#include <print>
#include <string>
#include <string_view>
#include <variant>

namespace error_mod {

    Error::Error(AssemblerError err_type, types_mod::FileLoc file_loc) :
    err_type(err_type) , file_loc(file_loc) { }

    std::string_view Error::fmt_err() const {
        return std::visit(overload{
            [](LexerError err) -> std::string_view {
                switch (err) {
                    case LexerError::IdentifierError:
                        return "Identifier tokenization error occurred at lexer stage";
                    case LexerError::PrefixedError:
                        return "Prefix tokenization error occurred at lexer stage";
                    case LexerError::NumLiteralError:
                        return "Numeric literal tokenization error occurred at lexer stage";
                    case LexerError::StrLiteralError:
                        return "String literal tokenization error occurred at lexer stage";
                    case LexerError::PunctuatorError:
                        return "Punctuator tokenization occurred at lexer stage";
                    default:
                        return "Unknown error occurred at lexer stage";
                }
            },
            [](ParserError err) -> std::string_view {
                switch (err) {
                    case ParserError::PlaceholderError:
                        return "Placeholder error message";
                    default:
                        return "Unknown error occurred at parser stage";
                }
            },
            [](ClassifierError err) -> std::string_view {
                switch (err) {
                    case ClassifierError::PlaceholderError:
                        return "Placeholder error message";
                    default:
                        return "Unknown error occurred at classification stage";
                }
            },
            [](SemanticError err) -> std::string_view {
                switch (err) {
                    case SemanticError::PlaceholderError:
                        return "Placeholder error message";
                    default:
                        return "Unknown error occurred at semantic analysis stage";
                }
            },
            [](ExpanderError err) -> std::string_view {
                switch (err) {
                    case ExpanderError::PlaceholderError:
                        return "Placeholder error message";
                    default:
                        return "Unknown error occurred at expansion stage";
                }
            },
            [](LayoutError err) -> std::string_view {
                switch (err) {
                    case LayoutError::PlaceholderError:
                        return "Placeholder error message";
                    case LayoutError::LinkerError:
                        return "Error encountered with the linker stage";
                    default:
                        return "Unknown error occurred at layout and linking stage";
                }
            },
            [](EncodingError err) -> std::string_view {
                switch (err) {
                    case EncodingError::PlaceholderError:
                        return "Placeholder error message";
                    default:
                        return "Unknown error occurred at encoding stage";
                }
            },
            [](MiscError err) -> std::string_view {
                switch (err) {
                    case MiscError::PlaceholderError:
                        return "Placeholder error message";
                    case MiscError::TargetFileError:
                        return "Error with the ISA target file spec";
                    default:
                        return "Unknown error occurred with the assembler";
                }
            },
        }, err_type);
    }

    // helper for below function
    std::string_view get_line_ref(
        std::ifstream& src,
        std::string& line_buf,
        size_t tgt_line,
        size_t tgt_col,
        uint8_t max_fwd_ref,
        uint8_t max_bwd_ref,
    ) {

        if (!src.is_open() || !src.good()) { panic::panic(); return {}; }
        src.clear();
        src.seekg(0);
        std::string line;   // for ref, only get 1 line at most
        size_t cur_line = 1;

        while (std::getline(src, line)) {
            if (cur_line == tgt_line) {
                if (tgt_col > line_buf.length()) { return {}; }
                size_t start = (tgt_col > max_bwd_ref) ? (tgt_col - max_bwd_ref) : 0;
                size_t end = std::min(line_buf.length(), tgt_col + max_fwd_ref + 1);
                return std::string_view(line_buf).substr(start, end - start);
            }
            cur_line++;
        }

        return {};
    }

    std::string Error::fmt_err_msg(std::ifstream& src, uint8_t max_fwd_ref, uint8_t max_bwd_ref) const {
        std::string out = std::format("ERROR: {}\n|\n", fmt_err()); // print prelimilary error lines

        if (file_loc.has_value()) {
            std::string line_buf;
            size_t tgt_line = file_loc->line;
            size_t tgt_col = file_loc->col;
            std::string_view line_ref = get_line_ref(src, line_buf, tgt_line, tgt_col, max_fwd_ref, max_bwd_ref);
        }
    }

    void ErrorLog::print_err_at_pos(size_t pos) const {

    }

    void ErrorLog::print_errs() const {

    }

    void ErrorLog::write_errs_to_log(std::ofstream& dest) const {
        
    }

}