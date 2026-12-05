#pragma once

#include <cstdint>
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
    struct DirSection { };
    struct DirSecType { SecType sec_type; };
    struct DirEqu { }; // covers both .equ and .set
    struct DirMacro { bool endm; }; // start macro (.macro) = 0, end macro (.endm) = 1
    struct DirInsByte { uint8_t val; };
    struct DirInsShort { uint16_t val; };
    struct DirInsInt { uint32_t val; };
    // struct DirAscii { std::string val; }

    // MDA SPECIFIC
    struct DirEntryN { uint8_t entry_num; };

    struct DirectiveType = std::variant<typename Types>;

    struct Directive {
        
    };

}