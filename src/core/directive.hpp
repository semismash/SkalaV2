#pragma once

#include <cstdint>
#include <string>
#include <variant>

namespace directive_mod {

    // enums
    enum class SecType {
        Text,
        Data,
        BSS,
        ROData,
    };

    // list of directive actions
    // SKALA DEFAULTS
    struct DirSection { };  // .section
    struct DirSecType { SecType sec_type; };    // .text, .data, .bss, .rodata
    struct DirEqu { }; // covers both .equ and .set
    struct DirMacro { bool endm; }; // start macro (.macro) = 0, end macro (.endm) = 1
    struct DirInsByte { uint8_t val; uint32_t qty; };   // .byte, .skip/.space, qty is number of values
    struct DirInsShort { uint16_t val; };   // .short/.hword
    struct DirInsInt { uint32_t val; }; // .int/.word
    struct DirAscii { std::string text; bool nullterm; };   // .ascii, .asciz/.string
    struct DirAlign { uint8_t align; }; // .align/.balign

    // MDA SPECIFIC
    struct DirMDAMagic { }; // .mda
    struct DirEntryN { uint8_t entry_num; }; // .entry0, .entry1, .entry2

    using DirectiveType = std::variant<
        DirSection, DirSecType, DirEqu, DirMacro, DirInsByte, DirInsShort, DirInsInt, DirAscii, DirAlign,
        DirMDAMagic, DirEntryN
    >;

    struct Directive {
        DirectiveType dir_type;
    };

}