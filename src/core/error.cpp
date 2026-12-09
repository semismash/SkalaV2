#include "error.hpp"
#include "../utils/panic.hpp"
#include "../utils/overload.hpp"
#include "types.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <format>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace error_mod {

    Error::Error(AssemblerError err_type, std::optional<types_mod::FileLoc> file_loc, std::string detail) :
        err_type(err_type) , file_loc(file_loc), detail(std::move(detail)) { }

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

    namespace {

        struct LineRef {
            std::string_view text;      // the part of the line that is displayed
            size_t arrow_offset;        // where the ^ goes inside that text
        };

        std::optional<LineRef> get_line_ref(
            std::ifstream& src,
            std::string& line_buf,
            size_t tgt_line,
            size_t tgt_col,
            uint8_t max_fwd_ref,
            uint8_t max_bwd_ref
        ) {
            if (!src.is_open()) { panic::panic("source file is not open"); }
            src.clear();
            src.seekg(0);
            size_t cur_line = 1;

            while (std::getline(src, line_buf)) {
                if (cur_line == tgt_line) {
                    if (!line_buf.empty() && line_buf.back() == '\r') { line_buf.pop_back(); }
                    if (tgt_col == 0 || tgt_col > line_buf.length() + 1) { return std::nullopt; }
                    const size_t col0 = tgt_col - 1;
                    const size_t start = (col0 > max_bwd_ref) ? (col0 - max_bwd_ref) : 0;
                    const size_t end = std::min(line_buf.length(), col0 + max_fwd_ref + 1);
                    return LineRef{std::string_view(line_buf).substr(start, end - start), col0 - start};
                }
                cur_line++;
            }

            return std::nullopt;
        }

    }

    void Error::fmt_err_msg(std::string& out, std::ifstream& src, uint8_t max_fwd_ref, uint8_t max_bwd_ref) const {
        out = std::format("ERROR: {}\n|\n", fmt_err()); // print prelimilary error lines
        if (!detail.empty()) { std::format_to(std::back_inserter(out), "| {}\n|\n", detail); }

        if (file_loc.has_value()) {
            std::string line_buf;
            size_t tgt_line = file_loc->line;
            size_t tgt_col = file_loc->col;
            auto ref_unpacked = get_line_ref(src, line_buf, tgt_line, tgt_col, max_fwd_ref, max_bwd_ref);
            if (ref_unpacked.has_value()) {
                std::format_to(std::back_inserter(out), "--> src-file.s:{}:{}\n", tgt_line, tgt_col); // replace src-file.s with file name (and match from file list once multi-file handling is added)
                std::string_view line_ref = ref_unpacked->text;
                std::format_to(std::back_inserter(out), "| {}\n", line_ref);
                size_t indent = ref_unpacked->arrow_offset;    // for arrow alignment
                std::format_to(std::back_inserter(out), "| {:<{}}{}", "", indent, "^\n"); // aligned arrow head
                std::format_to(std::back_inserter(out), "| {:<{}}{}", "", indent, "| HERE\n|\n"); // aligned marker + one line pretty printer padding :P
            }
        }

    }

    ErrorLog::ErrorLog(std::ifstream& src_file) :
        src_file(src_file) { }

    void ErrorLog::add(Error err) { log.push_back(std::move(err)); }
    bool ErrorLog::has_errors() const { return !log.empty(); }
    size_t ErrorLog::count() const { return log.size(); }

    bool ErrorLog::create_new_log_file() {
        std::ofstream file(LOG_FILE_NAME, std::ios::out | std::ios::trunc);
        if (!file.is_open()) {
            log_file = std::nullopt;
            return false;
        }
        log_file.emplace(std::move(file));
        return true;
    }

    void ErrorLog::print_err_at_pos(size_t pos) const {
        if (pos >= log.size()) { return; }
        const Error& err = log[pos];
        std::string err_msg;
        err.fmt_err_msg(err_msg, src_file);
        std::print("{}", err_msg);
    }

    void ErrorLog::print_errs() const {
        if (log.size() == 0) { return; }
        std::string err_msg;
        err_msg.reserve(ERR_MSG_RESERVE_LENGTH);
        for (const Error& err : log) {
            err_msg.clear();
            err.fmt_err_msg(err_msg, src_file);
            std::print("{}", err_msg);
        }
    }

    void ErrorLog::write_errs_to_log() {
        if (!log_file.has_value() || !log_file->is_open()) { return; }
        std::string err_msg;
        err_msg.reserve(ERR_MSG_RESERVE_LENGTH);
        for (const Error& err : log) {
            err_msg.clear();
            err.fmt_err_msg(err_msg, src_file);
            log_file->write(err_msg.data(), err_msg.size());
        }
        log_file->flush();
    }

}