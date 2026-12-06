#include "default_directives.hpp"

#include <string_view>

namespace default_directives_mod {

    namespace {

        using namespace target_mod;
        using namespace directive_mod;
        using types_mod::SecType;

        constexpr KwGroupID GROUP_SECTION_NAME = FIRST_DEFAULT_ID;          // .text .data .bss .rodata, their value is the SecType (so ".section .data" can use them)
        constexpr KwGroupID GROUP_DIRECTIVE_NAME = FIRST_DEFAULT_ID + 1;    // every other directive keyword

        // the token between operands of the default directives that take two or more, change it here for an ISA whose syntax has no commas (empty string = no separator token)
        const std::string OPERAND_SEPARATOR = ",";

        KeywordSpec section_keyword(KeywordID id, std::string_view name, SecType type) {
            return KeywordSpec{id, ".", name, static_cast<uint32_t>(type), GROUP_SECTION_NAME};
        }

        KeywordSpec directive_keyword(KeywordID id, std::string_view name) {
            return KeywordSpec{id, ".", name, 0, GROUP_DIRECTIVE_NAME};
        }

        // .text / .data / .bss / .rodata
        DirectiveSpec section_directive(DirectiveID id, KeywordID keyword, SecType type) {
            return DirectiveSpec{id, {PatternKeyword{keyword}}, Directive{DirSecType{type}}, DirPhase::Frontend, {}};
        }

        // .byte / .short / .hword / .int / .word: one value
        DirectiveSpec data_directive(DirectiveID id, KeywordID keyword, uint8_t width_bytes) {
            return DirectiveSpec{
                id,
                {PatternKeyword{keyword}, PatternValue{dir_fields::SINGLE_VALUE}},
                Directive{DirData{width_bytes, types_mod::Num{0}}},
                DirPhase::Backend,
                {SecType::Data, SecType::ROData}
            };
        }

        // .ascii / .asciz / .string: one string literal
        DirectiveSpec string_directive(DirectiveID id, KeywordID keyword, bool nullterm) {
            return DirectiveSpec{
                id,
                {PatternKeyword{keyword}, PatternString{dir_fields::STRING}},
                Directive{DirAscii{"", nullterm}},
                DirPhase::Backend,
                {SecType::Data, SecType::ROData}
            };
        }

        // .skip / .space: one count
        DirectiveSpec reserve_directive(DirectiveID id, KeywordID keyword) {
            return DirectiveSpec{
                id,
                {PatternKeyword{keyword}, PatternValue{dir_fields::SINGLE_VALUE}},
                Directive{DirReserve{types_mod::Num{0}}},
                DirPhase::Backend,
                {SecType::Data, SecType::ROData, SecType::BSS}
            };
        }

        // .align / .balign: one alignment value
        DirectiveSpec align_directive(DirectiveID id, KeywordID keyword) {
            return DirectiveSpec{
                id,
                {PatternKeyword{keyword}, PatternValue{dir_fields::SINGLE_VALUE}},
                Directive{DirAlign{types_mod::Num{0}}},
                DirPhase::Backend,
                {SecType::Data, SecType::ROData, SecType::BSS}
            };
        }

        // .equ / .set: ".equ NAME, value"
        DirectiveSpec equ_directive(DirectiveID id, KeywordID keyword) {
            std::vector<TokenPattern> pattern = {PatternKeyword{keyword}, PatternValue{dir_fields::NAME}};
            if (!OPERAND_SEPARATOR.empty()) { pattern.push_back(PatternPunct{OPERAND_SEPARATOR}); }
            pattern.push_back(PatternValue{dir_fields::SINGLE_VALUE});
            return DirectiveSpec{id, pattern, Directive{DirEqu{"", types_mod::Num{0}}}, DirPhase::Frontend, {}};
        }

        // .macro NAME followed by exactly `param_count` parameter names: ".macro NAME", ".macro NAME a", ".macro NAME a, b" ...
        DirectiveSpec macro_directive(DirectiveID id, uint8_t param_count) {
            std::vector<TokenPattern> pattern = {PatternKeyword{KW_MACRO}, PatternValue{dir_fields::NAME}};
            for (uint8_t i = 0; i < param_count; ++i) {
                if (i > 0 && !OPERAND_SEPARATOR.empty()) { pattern.push_back(PatternPunct{OPERAND_SEPARATOR}); }
                pattern.push_back(PatternValue{dir_fields::PARAMS});
            }
            return DirectiveSpec{id, pattern, Directive{DirMacro{false, "", {}}}, DirPhase::Frontend, {}};
        }

    }

    std::vector<KeywordSpec> default_directive_keywords() {
        return {
            section_keyword(KW_TEXT, "text", SecType::Text),
            section_keyword(KW_DATA, "data", SecType::Data),
            section_keyword(KW_BSS, "bss", SecType::BSS),
            section_keyword(KW_RODATA, "rodata", SecType::ROData),
            directive_keyword(KW_SECTION, "section"),
            directive_keyword(KW_EQU, "equ"),
            directive_keyword(KW_SET, "set"),
            directive_keyword(KW_MACRO, "macro"),
            directive_keyword(KW_ENDM, "endm"),
            directive_keyword(KW_BYTE, "byte"),
            directive_keyword(KW_SHORT, "short"),
            directive_keyword(KW_HWORD, "hword"),
            directive_keyword(KW_INT, "int"),
            directive_keyword(KW_WORD, "word"),
            directive_keyword(KW_ASCII, "ascii"),
            directive_keyword(KW_ASCIZ, "asciz"),
            directive_keyword(KW_STRING, "string"),
            directive_keyword(KW_SKIP, "skip"),
            directive_keyword(KW_SPACE, "space"),
            directive_keyword(KW_ALIGN, "align"),
            directive_keyword(KW_BALIGN, "balign"),
        };
    }

    std::vector<DirectiveSpec> default_directive_specs() {
        return {
            section_directive(DIR_TEXT, KW_TEXT, SecType::Text),
            section_directive(DIR_DATA, KW_DATA, SecType::Data),
            section_directive(DIR_BSS, KW_BSS, SecType::BSS),
            section_directive(DIR_RODATA, KW_RODATA, SecType::ROData),

            // ".section .data": the section kind is the value of the keyword that was written, the parser fills it into the prototype
            DirectiveSpec{
                DIR_SECTION,
                {PatternKeyword{KW_SECTION}, PatternGroup{GROUP_SECTION_NAME, dir_fields::SECTION}},
                Directive{DirSecType{SecType::Text}},
                DirPhase::Frontend,
                {}
            },

            equ_directive(DIR_EQU, KW_EQU),
            equ_directive(DIR_SET, KW_SET),

            // macros take a fixed number of parameters, one directive per count (0 to 3), delete lines here to allow fewer
            macro_directive(DIR_MACRO_0, 0),
            macro_directive(DIR_MACRO_1, 1),
            macro_directive(DIR_MACRO_2, 2),
            macro_directive(DIR_MACRO_3, 3),
            DirectiveSpec{
                DIR_ENDM,
                {PatternKeyword{KW_ENDM}},
                Directive{DirMacro{true, "", {}}},
                DirPhase::Frontend,
                {}
            },

            data_directive(DIR_BYTE, KW_BYTE, 1),
            data_directive(DIR_SHORT, KW_SHORT, 2),
            data_directive(DIR_HWORD, KW_HWORD, 2),
            data_directive(DIR_INT, KW_INT, 4),
            data_directive(DIR_WORD, KW_WORD, 4),

            string_directive(DIR_ASCII, KW_ASCII, false),
            string_directive(DIR_ASCIZ, KW_ASCIZ, true),
            string_directive(DIR_STRING, KW_STRING, true),

            reserve_directive(DIR_SKIP, KW_SKIP),
            reserve_directive(DIR_SPACE, KW_SPACE),

            align_directive(DIR_ALIGN, KW_ALIGN),
            align_directive(DIR_BALIGN, KW_BALIGN),
        };
    }

    void add_default_directives(Target& target) {
        const std::vector<KeywordSpec> keywords = default_directive_keywords();
        const std::vector<DirectiveSpec> specs = default_directive_specs();
        target.kw_list.insert(target.kw_list.end(), keywords.begin(), keywords.end());
        target.dir_list.insert(target.dir_list.end(), specs.begin(), specs.end());
    }

}