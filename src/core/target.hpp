#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <optional>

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
    */

    using KeywordID = std::uint16_t;
    using KwGroupID = std::uint16_t;

    struct KeywordSpec {
        KeywordID id;   // keyword name
        std::optional<std::string_view> prefix; // optional prefix (e.g. @na will be prefix="@" and name="na")
        std::string_view name; // keyword name
        KwGroupID group_id; // what group it belongs to
    };

    struct InstructionSpec { 

    };

    struct PseudoInstSpec { };
    struct DirectiveSpec { };
    struct MemLayout { };

    // target struct used by rest of the assembler
    struct Target {
        std::string target_name;
        std::vector<KeywordSpec> kw_list;
        std::vector<InstructionSpec> inst_fmts;
        std::vector<PseudoInstSpec> ps_fmts;
        std::vector<DirectiveSpec> dir_fmts;
        MemLayout mem_layout;
    };

}