#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace types_mod {

    using Num = int64_t;
    using FieldID = uint16_t;
    struct Slice { uint8_t lo; uint8_t width; };   // bits [lo, lo + width) of a value
    struct SymbolReference { std::string name; std::optional<Slice> slice; };
    using OperandValue = std::variant<Num, SymbolReference, std::string>;   // string added for .ascii/.asciz operands
    using MatchedFields = std::vector<std::pair<FieldID, OperandValue>>;

    using KeywordID = uint16_t;
    using KwGroupID = uint16_t;
    using InstructionID = uint16_t;
    using PseudoInstID = uint16_t;
    using DirectiveID = uint16_t;
    using MemIndex = uint16_t;
    using TableID = std::size_t;

    struct FileLoc {    // file location for debugging
        std::size_t file_id;
        std::size_t line;
        std::size_t col;
        FileLoc() = default;
    };

    enum class SecType {
        Text,
        Data,
        BSS,
        ROData,
    };

}