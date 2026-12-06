#pragma once

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "types.hpp"

namespace directive_mod {

    // list of directive actions
    // SKALA DEFAULTS
    struct DirSecType { types_mod::SecType sec_type; };    // .text, .data, .bss, .rodata
    struct DirEqu { std::string name; types_mod::OperandValue value; }; // covers both .equ and .set
    struct DirMacro { bool endm; std::string name; std::vector<std::string> params; }; // start macro (.macro) = 0, end macro (.endm) = 1
    struct DirData { uint8_t width_bytes; types_mod::OperandValue value; };   // .byte (1), .short/.hword (2), .int/.word (4), one value per directive
    struct DirReserve { types_mod::OperandValue count; };   // .skip/.space, count is the number of zero bytes

    struct DirAscii { std::string text; bool nullterm; };   // .ascii, .asciz/.string
    struct DirAlign { types_mod::OperandValue align; }; // .align/.balign

    // MDA SPECIFIC
    struct DirMDAMagic { }; // .mda
    struct DirEntryN { uint8_t entry_num; }; // .entry0, .entry1, .entry2

    using DirectiveType = std::variant<
        DirSecType, DirEqu, DirMacro, DirData, DirReserve, DirAscii, DirAlign,
        DirMDAMagic, DirEntryN
    >;

    struct Directive {
        DirectiveType dir_type;
    };

    enum class DirPhase : uint8_t { Frontend, Backend };    // Frontend = classifier, Backend = layout

    namespace dir_fields {
        // 0xF000 and above are reserved for the assembler's own ids, targets keep theirs below
        constexpr types_mod::FieldID STRING = 0xF001;           // a string literal (.ascii, .asciz)
        constexpr types_mod::FieldID NAME = 0xF002;             // a symbol name being defined (.equ, .macro)
        constexpr types_mod::FieldID SINGLE_VALUE = 0xF003;     // one number/symbol (.byte/.short/.int value, .equ value, .skip count, .align value)
        constexpr types_mod::FieldID PARAMS = 0xF004;           // a macro parameter name (stored once per parameter, in order)
        constexpr types_mod::FieldID SECTION = 0xF005;          // section kind (value of the section-name keyword)
    }

}