#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <typeindex>
#include <variant>
#include <vector>
#include <optional>

#include "directive.hpp"
#include "token.hpp"

namespace target_mod {

    /*
        target.hpp file is essentially ISA agnostic, interface between the core assembler and the ISA specification.
        Requires the following from the target ISA:
        - Names: Mnemonics, keywords, registers, and ISA-specific terms.
        - Memory: Unit sizes/widths, layouts, fields, padding, and endianness.
        - Prefixes: Sigils for prefixed identifiers (pseudoinstructions, keywords, etc.).
        - Instructions: Mnemonics, operand formats, and alternative representations.
        - Pseudoinstructions: Mnemonics, operand formats, aliases, and expansion templates.
        - Directives: Mnemonics, stage (frontend/backend), and handler ID tags.
        - Encoding: Fieldwise bit-formats per instruction and section-to-memory mappings.
        - ISA Identifier: Target name/prefix for diagnostic and error messages.
        - Conditional Expansions (Inst & Pseudo): Range-based relaxation (near/far),
          immediate size bounds, operand type (label vs. literal), optional operands
          (overloading), and register comparisons (e.g., subtraction sequences).

        EACH TERM EXPLAINED (as far how the assembler concerns it, in its ISA-agnostic faction):
        1) A KEYWORD is a single signifcant alphanumeric token (+optional prefix) which carries special value during assembly
        2) An INSTRUCTION is a series of tokens in a single line which only expands to ONE SLOT in encoding
        3) A PSEUDOINSTRUCTION is a series of a tokens in a single line which can expand to ONE OR MORE SLOTS in encoding, also supports conditional expansions
        4) A DIRECTIVE is a single assembler specific keyword which is used by the assembler to perform a certain action
    */

    // <---------- DEFINITIONS ---------->

    using KeywordID = uint16_t;
    using KwGroupID = uint16_t;
    using FieldID = uint16_t;

    // encoding range
    struct EncRange {
        uint16_t lo;
        uint16_t hi;
        constexpr uint16_t width() const { return (hi - lo) + 1; }
    }; // encoding bits range <LOW, HIGH>, HIGH must be greater than LOW

    // field encoding
    struct FieldEnc {
        FieldID id;                     // field ID
        std::vector<EncRange> ranges;   // if encoding for a single field is split across multiple ranges
        bool is_signed;                 // handles signed encoding
        bool is_pc_relative;            // for labels and shit
        int64_t pc_base = 1;            // distance counted from this instruction's PC address (acc to location counter)
        int64_t bias = 0;               // offset -> encoded value = operand - bias
        bool imem_wrap = false;         // adjusts encoding based on whether it wraps around memory (to range -size/2 and size/2 - 1), useful for wrapping jumps to prevent out of bounds accesses
    };

    // map tokens to fields
    struct PatternPunct { std::string punct; };
    struct PatternKeyword { KeywordID id; };
    struct PatternGroup { KwGroupID group; FieldID field; };
    struct PatternValue { FieldID field; };
    using TokenPattern = std::variant<PatternPunct, PatternKeyword, PatternGroup, PatternValue>;

    // conditions: compare one field against a constant or another field to dictate expansion, enum gives comparison type
    enum class ConditionType { EQ, NE, GT, GE, LT, LE };
    template <typename T> struct CompConst { ConditionType cond_type; FieldID field_1; T value; };
    struct CompField { ConditionType cond_type; FieldID field_1; FieldID field_2; };

    using ConditionID = uint16_t;
    struct Condition {
        ConditionID id;
        // type for variant of CompConst and CompField, yet to add cuz my dumbass brain can't figure out the implementation
    };

    // Main Target Field Defs
    // --------------------------------------------------------------------------------

    // 1) Keywords
    struct KeywordSpec {
        KeywordID id;   // keyword name
        std::optional<std::string_view> prefix; // optional prefix (e.g. @na will be prefix="@" and name="na")
        std::string_view name; // keyword name
        uint32_t value;
        KwGroupID group_id; // what group it belongs to
    };

    // 2) Instructions
    using InstructionID = uint16_t;
    struct InstructionSpec { 
        InstructionID id;
        std::vector<TokenPattern> tkn_map;
        std::vector<FieldEnc> enc_map;
        uint8_t filler = 0; // filler element, for every unused field bit in an instruction, the next bit of filler will be inserted into that unused bit
    };

    // 3) Pseudo-instructions
    using PseudoInstID = uint16_t;
    struct PseudoInstSpec { 
        PseudoInstID id;
        std::vector<TokenPattern> tkn_map;
        std::vector<Condition> cond_list;
        // type for list of instruction expansions corresponding to condition, either that or a single default expansion that always happens no matter what
    };

    // 4) Directives
    using DirectiveID = uint16_t;
    struct DirectiveSpec { 
        DirectiveID id;
        std::vector<TokenPattern> tkn_map;
        directive_mod::Directive dir;
    };

    struct MemLayout { 
        int8_t inst_width;
        // complete this
    };

    // --------------------------------------------------------------------------------

    // target struct used by rest of the assembler
    struct Target {
        std::string target_name;
        std::vector<KeywordSpec> kw_list;
        std::vector<InstructionSpec> inst_list;
        std::vector<PseudoInstSpec> ps_list;
        std::vector<DirectiveSpec> dir_list;
        MemLayout mem_layout;
    };

}