#pragma once

#include <cstdint>
#include <string>
#include <string_view>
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
        3) A PSEUDOINSTRUCTION is a series of a tokens in a single line which can expand to ONE OR MORE SLOTS in encoding
        4) A DIRECTIVE is a single assembler specific keyword which is used by the assembler to perform a certain action
    */

    using KeywordID = std::uint16_t;
    using KwGroupID = std::uint16_t;

    struct KeywordSpec {
        KeywordID id;   // keyword name
        std::optional<std::string_view> prefix; // optional prefix (e.g. @na will be prefix="@" and name="na")
        std::string_view name; // keyword name
        KwGroupID group_id; // what group it belongs to
    };

    using InstructionID = uint16_t;
    struct InstructionSpec { 
        InstructionID id;
        std::vector<token_mod::Token> fmt;
    };

    struct PseudoInstSpec { };
    struct DirectiveSpec { };
    struct MemLayout { };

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