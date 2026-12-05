#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <typeindex>
#include <vector>
#include <optional>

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

    // <---------- HELPERS ---------->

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
    };

    // map tokens to fields
    struct TokenFieldMap {
        FieldID id;
        std::type_index tkn_type;       // checks only the type, not the contents
    };

    // conditions: compare one field against a constant or another field to dictate expansion, enum gives comparison type
    enum class ConditionType {
        Greater,
        Equal,
        Lesser
    };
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
    using KeywordID = uint16_t;
    using KwGroupID = uint16_t;
    struct KeywordSpec {
        KeywordID id;   // keyword name
        std::optional<std::string_view> prefix; // optional prefix (e.g. @na will be prefix="@" and name="na")
        std::string_view name; // keyword name
        KwGroupID group_id; // what group it belongs to
    };

    // 2) Instructions
    using InstructionID = uint16_t;
    struct InstructionSpec { 
        InstructionID id;
        std::vector<TokenFieldMap> tkn_map;
        std::vector<FieldEnc> enc_map;
        uint8_t filler = 0; // filler element, for every unused field bit in an instruction, the next bit of filler will be inserted into that unused bit
    };

    // 3) Pseudo-instructions
    using PseudoInstID = uint16_t;
    struct PseudoInstSpec { 
        PseudoInstID id;
        std::vector<TokenFieldMap> tkn_map;
        std::vector<Condition> cond_list;
        // type for list of instruction expansions corresponding to condition, either that or a single default expansion that always happens no matter what
    };

    // 4) Directives
    struct DirectiveSpec { };
    struct MemLayout { };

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