#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <variant>
#include <vector>
#include <optional>

#include "directive.hpp"
#include "types.hpp"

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

    using KeywordID = types_mod::KeywordID;
    using KwGroupID = types_mod::KwGroupID;
    using InstructionID = types_mod::InstructionID;
    using PseudoInstID = types_mod::PseudoInstID;
    using DirectiveID = types_mod::DirectiveID;

    using FieldID = types_mod::FieldID;
    using Slice = types_mod::Slice;
    using SymbolReference = types_mod::SymbolReference;
    using OperandValue = types_mod::OperandValue;
    using MatchedFields = types_mod::MatchedFields;

    // encoding range
    struct EncRange {
        uint16_t lo;
        uint16_t hi;
        constexpr uint16_t width() const { return (hi - lo) + 1; }
    }; // encoding bits range <LOW, HIGH>, HIGH must be greater than LOW

    // encoding
    struct FieldEnc {
        FieldID id;                     // field ID
        std::vector<EncRange> ranges;   // if encoding for a single field is split across multiple ranges
        bool is_signed;                 // handles signed encoding
        bool is_pc_relative;            // for labels and shit
        int64_t pc_base = 1;            // distance counted from this instruction's PC address (acc to location counter)
        int64_t bias = 0;               // offset -> encoded value = operand - bias
        bool imem_wrap = false;         // adjusts encoding based on whether it wraps around memory (to range -size/2 and size/2 - 1), useful for wrapping jumps to prevent out of bounds accesses
    };
    struct FixedEnc { EncRange range; uint64_t value; };
    using EncPattern = std::variant<FieldEnc, FixedEnc>;

    // map tokens to fields
    struct PatternPunct { std::string punct; };
    struct PatternKeyword { KeywordID id; };
    struct PatternGroup { KwGroupID group; FieldID field; };
    struct PatternValue { FieldID field; };
    struct PatternString { FieldID field; };    // string literal
    using TokenPattern = std::variant<PatternPunct, PatternKeyword, PatternGroup, PatternValue, PatternString>;

    // conditions: compare one field against a constant or another field to dictate expansion, enum gives comparison type
    enum class Cmp { EQ, NE, GT, GE, LT, LE };
    struct CondConst { Cmp op; FieldID field; types_mod::Num value; };  // compare field to constant value
    struct CondField { Cmp op; FieldID field_a; FieldID field_b; }; // compare two fields together
    struct CondIsSymbol { FieldID field; bool want; };  // check if symbol (variable/label), want determines if condition evaluates to true or false
    using Condition = std::variant<CondConst, CondField, CondIsSymbol>;

    struct UseField { FieldID field; std::optional<Slice> slice; }; // copy what the user wrote (optionally slice some bits)
    struct UseConstant { types_mod::Num number; };
    struct UseLocalLabel { uint8_t label_index; };  // address of a spot inside this same expansion
    using FieldSource = std::variant<UseField, UseConstant, UseLocalLabel>;

    struct FieldAssignment { FieldID target; FieldSource source; };

    struct InstEmit {   // instruction emitted by pseudoinst
        InstructionID id;
        std::vector<FieldAssignment> assignments;
        std::optional<uint8_t> local_label_here;    // defines local label n at this instruction
    };

    struct PseudoExpansion {
        std::vector<Condition> conditions;      // all must hold for this expansion, expansion will always happen if empty
        std::vector<InstEmit> emitted_insts;
        std::vector<uint8_t> local_labels_at_end;   // local labels placed after the last emitted instruction
    };

    enum class ByteOrder : uint8_t { LittleEndian, BigEndian };
    struct MemBlock {
        std::string name;       // name of mem section
        uint16_t addr_bits;     // no. of bits one address holds
        uint64_t default_size;  // default size in number of units (can be overriden by linker)
        bool is_imem;           // true = imem (has code), false = dmem
        uint16_t padding;       // pad with zeros until the size is a multiple of 'padding' (prevent partial word loading)
        ByteOrder byte_order;   // little or big endian
    };
    struct SectionBinding { types_mod::SecType section; types_mod::MemIndex mem_index; };  // mem index is the position of memories in the memblocks list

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
    struct InstructionSpec {
        InstructionID id;
        std::vector<TokenPattern> tkn_pat;
        std::vector<EncPattern> enc_pat;
    };

    // 3) Pseudo-instructions
    struct PseudoInstSpec {
        PseudoInstID id;
        std::vector<TokenPattern> tkn_pat;
        std::vector<PseudoExpansion> ps_exp;
    };

    // 4) Directives
    struct DirectiveSpec {
        DirectiveID id;
        std::vector<TokenPattern> tkn_pat;
        directive_mod::Directive dir;   // directive 
        directive_mod::DirPhase phase;  // whether its frontend or backend
        std::vector<types_mod::SecType> legal_sections;     // sections that it is allowed in (empty = anywhere)
    };

    // program rules for directives
    struct ProgramRules {
        std::optional<DirectiveID> must_be_first;
        std::vector<DirectiveID> required_exactly_once;
    };

    struct MemLayout {
        uint16_t inst_width;    // bits per instruction slot
        std::vector<MemBlock> mem_blocks;
        std::vector<SectionBinding> sections;
    };

    // --------------------------------------------------------------------------------

    // target struct used by rest of the assembler
    struct Target {
        std::string target_name;
        std::vector<KeywordSpec> kw_list;
        std::vector<InstructionSpec> inst_list;
        std::vector<PseudoInstSpec> ps_list;
        std::vector<DirectiveSpec> dir_list;
        ProgramRules program_rules;
        MemLayout mem_layout;
    };

}