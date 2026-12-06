#pragma once

#include <cstdint>
#include <vector>

#include "target.hpp"

namespace default_directives_mod {

    // ids from FIRST_DEFAULT_ID upwards are reserved for these default directives, a target keeps its own keyword/directive/field ids below it
    constexpr uint16_t FIRST_DEFAULT_ID = 0xF000;

    enum DefaultKeyword : target_mod::KeywordID {
        KW_TEXT = FIRST_DEFAULT_ID, KW_DATA, KW_BSS, KW_RODATA, KW_SECTION,
        KW_EQU, KW_SET, KW_MACRO, KW_ENDM,
        KW_BYTE, KW_SHORT, KW_HWORD, KW_INT, KW_WORD,
        KW_ASCII, KW_ASCIZ, KW_STRING,
        KW_SKIP, KW_SPACE, KW_ALIGN, KW_BALIGN
    };

    enum DefaultDirective : target_mod::DirectiveID {
        DIR_TEXT = FIRST_DEFAULT_ID, DIR_DATA, DIR_BSS, DIR_RODATA, DIR_SECTION,
        DIR_EQU, DIR_SET, DIR_MACRO_0, DIR_MACRO_1, DIR_MACRO_2, DIR_MACRO_3, DIR_ENDM,   // DIR_MACRO_n = .macro with n parameters
        DIR_BYTE, DIR_SHORT, DIR_HWORD, DIR_INT, DIR_WORD,
        DIR_ASCII, DIR_ASCIZ, DIR_STRING,
        DIR_SKIP, DIR_SPACE, DIR_ALIGN, DIR_BALIGN
    };

    std::vector<target_mod::KeywordSpec> default_directive_keywords();      // the ".text", ".byte" ... keywords
    std::vector<target_mod::DirectiveSpec> default_directive_specs();       // the directives that use them
    void add_default_directives(target_mod::Target& target);                // appends both to target.kw_list and target.dir_list, call it before adding the target's own directives

}