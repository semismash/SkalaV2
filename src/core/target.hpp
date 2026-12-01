#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

// Everything the assembler needs to know about ONE ISA, as plain data. A target (target/<isa>/) fills in a `Target`, the stages
// only ever see a `const Target&`.

namespace target_mod {

    // ---- bits and fields
    struct BitRange { std::uint8_t hi, lo; };                       // inclusive, bit 0 = LSB of the instruction unit
    struct FixedBits { BitRange range; std::uint64_t value; };      // opcode, funct

    struct Field {
        std::string_view name;
        std::vector<BitRange> bits;         // concatenated, most significant range first
        bool is_signed = false;
        std::int64_t bias = 0;              // operand value = raw value + bias
        std::uint8_t suffix_bits = 0;       // this many LOW bits of the value live in the unit that follows (lli)
        bool pc_relative = false;           // value = target - (instruction address + pc_base)
        std::int64_t pc_base = 1;
        bool wraps = false;                 // pc-relative value taken the short way round the memory (jnl)

        std::uint8_t width() const {
            std::uint8_t total = 0;
            for (const BitRange& r : bits) { total = static_cast<std::uint8_t>(total + (r.hi - r.lo + 1)); }
            return total;
        }
        std::uint8_t value_bits() const { return static_cast<std::uint8_t>(width() + suffix_bits); }
        std::int64_t min_value() const { return (is_signed ? -(std::int64_t{1} << (value_bits() - 1)) : 0) + bias; }
        std::int64_t max_value() const {
            const std::uint8_t n = value_bits();
            return (is_signed ? (std::int64_t{1} << (n - 1)) - 1 : (std::int64_t{1} << n) - 1) + bias;
        }
    };

    // ---- operand syntax
    enum class OperandKind : std::uint8_t { Reg, Imm, Label, Mem, Named, Keyword, Keywords };

    struct ValueRange { std::int64_t lo, hi; };
    struct KeywordEffect { std::string_view name; std::string_view field; std::int64_t value = 0; };   // "@name" sets field = value

    struct OperandSpec {
        OperandKind kind;
        std::string_view field{};               // receives the value (Mem: the offset field)
        std::string_view base_field{};          // Mem: the register field of "offset(reg)"
        std::string_view group{};               // Named: vocabulary group
        char prefix = '\0';                     // '#' for pins and cfg targets
        bool optional = false;                  // Keyword: may be left out
        std::optional<ValueRange> range{};      // narrower than the field (pins: 0 to 23)
        std::vector<KeywordEffect> keywords{};
    };

    struct FieldValue { std::string_view field; std::int64_t value; };

    // One way of writing an instruction. The analyzer takes the first form whose operands match.
    struct Form {
        std::vector<OperandSpec> operands;
        std::vector<FieldValue> implied;        // fields this form sets (add rd, ... implies wb = 1)
    };

    // ---- instructions (one entry per ENCODING: jof has two, `name` is unique, `mnemonic` is what the user writes)
    struct Encoding {
        std::string_view type;                  // "RR", "RI-A" ... for listings
        std::vector<FixedBits> fixed;
        std::vector<Field> fields;              // every field an operand, keyword or form can set
        std::vector<BitRange> reserved;         // must be 0
        std::uint8_t units = 1;                 // 2 for an instruction with a suffix unit (lli)
    };

    struct InstrDesc {
        std::string_view name;
        std::string_view mnemonic;
        Encoding encoding;
        std::vector<Form> forms;

        std::optional<std::uint32_t> find_field(std::string_view field_name) const {    // index into encoding.fields
            for (std::uint32_t i = 0; i < encoding.fields.size(); ++i) {
                if (encoding.fields[i].name == field_name) { return i; }
            }
            return std::nullopt;
        }
    };

    // ---- pseudoinstructions: templates of real instructions
    enum class TemplateKind : std::uint8_t {
        Arg,            // operand `index` of the call, as written
        Int,            // the number `value`
        Reg,            // register number `value`
        Name,           // identifier `text` (a flag name)
        Keyword,        // "@text"
        InverseOf,      // inverse of the keyword that is operand `index` of the call
        Local,          // local label `index` of this expansion
        Mem,            // value(reg): offset `value`, base register `index`
    };

    enum class Transform : std::uint8_t { None, Low24, High8 };

    struct TemplateOperand {
        TemplateKind kind;
        std::int64_t value = 0;
        std::uint8_t index = 0;
        std::string_view text{};
        Transform transform = Transform::None;
    };

    struct TemplateInst {
        std::string_view mnemonic;                  // empty: only the label
        std::vector<TemplateOperand> operands;
        std::int8_t label_before = -1;              // define local label n here, -1 for none
    };

    using Body = std::vector<TemplateInst>;

    enum class CondKind : std::uint8_t {
        Always,
        ArgsEqual,                  // operands a and b are the same
        AllArgsEqual,               // operands a, b and c are the same
        ConstantInRange,            // operand a is a plain constant in lo..hi
        LabelOrConstantInRange,     // operand a is a label, or a constant in lo..hi
    };

    struct Condition {
        CondKind kind = CondKind::Always;
        std::uint8_t a = 0, b = 0, c = 0;
        std::int64_t lo = 0, hi = 0;
    };

    struct Case { Condition when; Body body; };

    // `cases`: the first case that holds is the expansion. `forms`: relaxable, candidates smallest first, layout takes the first that reaches.
    struct PseudoDesc {
        std::string_view name;                      // with the '$'
        std::vector<OperandSpec> operands{};
        std::vector<Case> cases{};
        std::vector<Body> forms{};
    };

    // ---- vocabulary
    struct NamedValue { std::string_view name; std::int64_t value; };
    struct NameGroup { std::string_view group; std::vector<NamedValue> names; };
    struct KeywordPair { std::string_view a, b; };

    struct Vocabulary {
        std::vector<NamedValue> registers;
        std::vector<NameGroup> groups;              // "flags", "cfg_targets"
        std::vector<NamedValue> constants;          // predefined symbols (M_Z ...)
        std::vector<KeywordPair> inverse_keywords;
    };

    // ---- directives
    enum class SectionKind : std::uint8_t { Text, Data, Bss, Rodata };
    enum class Phase : std::uint8_t { Frontend, Backend };

    // The core implements each action once; a directive entry only names one.
    enum class DirectiveAction : std::uint8_t {
        SwitchSection,      // param: SectionKind (".section" reads it from its argument)
        DefineConstant,     // .equ / .set
        BeginMacro,
        EndMacro,
        EmitData,           // param: width in bytes
        EmitString,         // param: 1 = add a terminating zero
        Reserve,            // .skip / .space
        Align,
        PlaceMarker,        // param: marker id (MDA: entry number)
        RequireHeader,      // file must start with this directive (.mda)
    };

    enum class ArgShape : std::uint8_t { None, SectionName, NameAndValue, MacroHeader, Value, Values, Strings };

    struct DirectiveDesc {
        std::vector<std::string_view> names;        // aliases
        DirectiveAction action;
        Phase phase;
        ArgShape args = ArgShape::None;
        std::int64_t param = 0;
        std::vector<SectionKind> legal_in;          // empty: every section
    };

    // GAS-style directives every target can start from.
    inline std::vector<DirectiveDesc> standard_directives() {
        using A = DirectiveAction;
        using S = SectionKind;
        const std::vector<S> data = {S::Data, S::Rodata};
        const std::vector<S> any_data = {S::Data, S::Rodata, S::Bss};
        const auto section = [](std::string_view name, S kind) {
            return DirectiveDesc{{name}, A::SwitchSection, Phase::Frontend, ArgShape::None, static_cast<std::int64_t>(kind), {}};
        };
        return {
            section(".text", S::Text), section(".data", S::Data), section(".bss", S::Bss), section(".rodata", S::Rodata),
            {{".section"}, A::SwitchSection, Phase::Frontend, ArgShape::SectionName, 0, {}},
            {{".equ", ".set"}, A::DefineConstant, Phase::Frontend, ArgShape::NameAndValue, 0, {}},
            {{".macro"}, A::BeginMacro, Phase::Frontend, ArgShape::MacroHeader, 0, {}},
            {{".endm"}, A::EndMacro, Phase::Frontend, ArgShape::None, 0, {}},
            {{".byte"}, A::EmitData, Phase::Backend, ArgShape::Values, 1, data},
            {{".short", ".hword"}, A::EmitData, Phase::Backend, ArgShape::Values, 2, data},
            {{".int", ".word"}, A::EmitData, Phase::Backend, ArgShape::Values, 4, data},
            {{".ascii"}, A::EmitString, Phase::Backend, ArgShape::Strings, 0, data},
            {{".asciz", ".string"}, A::EmitString, Phase::Backend, ArgShape::Strings, 1, data},
            {{".skip", ".space"}, A::Reserve, Phase::Backend, ArgShape::Value, 0, any_data},
            {{".align", ".balign"}, A::Align, Phase::Backend, ArgShape::Value, 0, any_data},
        };
    }

    struct MarkerRule { std::int64_t id; std::string_view directive; };    // must appear exactly once

    // ---- memory
    enum class ByteOrder : std::uint8_t { Little, Big };

    struct MemoryDesc {
        std::string_view name;
        std::uint8_t unit_bits;         // what one address holds (IMEM 16, DMEM 8)
        std::uint64_t size_units;       // default size
        bool holds_code = false;
        std::uint8_t pad_units = 1;     // contents padded with zeros to a multiple of this
    };

    struct SectionBinding { SectionKind section; std::string_view memory; };

    struct MemoryModel {
        std::vector<MemoryDesc> memories;
        std::vector<SectionBinding> sections;
        ByteOrder byte_order = ByteOrder::Little;
    };

    // ---- the target
    struct Target {
        std::string_view name;
        std::vector<InstrDesc> instructions;
        std::vector<PseudoDesc> pseudos;
        Vocabulary vocabulary;
        std::vector<DirectiveDesc> directives;
        MemoryModel memory;
        std::vector<MarkerRule> required_markers;

        // Lookups return indexes into the tables above (linear scans, the tables are small).
        std::vector<std::uint32_t> find_instructions(std::string_view mnemonic) const {     // every encoding of a mnemonic
            std::vector<std::uint32_t> found;
            for (std::uint32_t i = 0; i < instructions.size(); ++i) {
                if (instructions[i].mnemonic == mnemonic) { found.push_back(i); }
            }
            return found;
        }

        std::optional<std::uint32_t> find_pseudo(std::string_view pseudo_name) const {      // with the '$'
            for (std::uint32_t i = 0; i < pseudos.size(); ++i) {
                if (pseudos[i].name == pseudo_name) { return i; }
            }
            return std::nullopt;
        }

        std::optional<std::uint32_t> find_directive(std::string_view directive_name) const {
            for (std::uint32_t i = 0; i < directives.size(); ++i) {
                const auto& n = directives[i].names;
                if (std::find(n.begin(), n.end(), directive_name) != n.end()) { return i; }
            }
            return std::nullopt;
        }

        std::optional<std::int64_t> find_register(std::string_view reg_name) const { return value_of(vocabulary.registers, reg_name); }
        std::optional<std::int64_t> find_constant(std::string_view constant_name) const { return value_of(vocabulary.constants, constant_name); }

        std::optional<std::int64_t> find_named(std::string_view group, std::string_view value_name) const {
            for (const NameGroup& g : vocabulary.groups) {
                if (g.group == group) { return value_of(g.names, value_name); }
            }
            return std::nullopt;
        }

        std::optional<std::string_view> inverse_of_keyword(std::string_view keyword) const {
            for (const KeywordPair& p : vocabulary.inverse_keywords) {
                if (p.a == keyword) { return p.b; }
                if (p.b == keyword) { return p.a; }
            }
            return std::nullopt;
        }

        std::optional<std::uint32_t> memory_of(SectionKind kind) const {                    // index into memory.memories
            for (const SectionBinding& s : memory.sections) {
                if (s.section != kind) { continue; }
                for (std::uint32_t i = 0; i < memory.memories.size(); ++i) {
                    if (memory.memories[i].name == s.memory) { return i; }
                }
            }
            return std::nullopt;
        }

    private:
        static std::optional<std::int64_t> value_of(const std::vector<NamedValue>& list, std::string_view n) {
            for (const NamedValue& v : list) {
                if (v.name == n) { return v.value; }
            }
            return std::nullopt;
        }
    };

    // ---- builders: short names so a table reads like the syntax it describes (target/<isa>/ only)
    namespace make {

        inline OperandSpec reg(std::string_view field) { return {.kind = OperandKind::Reg, .field = field}; }
        inline OperandSpec imm(std::string_view field, std::optional<ValueRange> range = std::nullopt) { return {.kind = OperandKind::Imm, .field = field, .range = range}; }
        inline OperandSpec label(std::string_view field) { return {.kind = OperandKind::Label, .field = field}; }
        inline OperandSpec mem(std::string_view offset_field, std::string_view base_field) { return {.kind = OperandKind::Mem, .field = offset_field, .base_field = base_field}; }
        inline OperandSpec pin(std::string_view field) { return {.kind = OperandKind::Imm, .field = field, .prefix = '#', .range = ValueRange{0, 23}}; }
        inline OperandSpec named(std::string_view group, std::string_view field, char prefix = '\0') { return {.kind = OperandKind::Named, .field = field, .group = group, .prefix = prefix}; }
        inline OperandSpec keyword(std::vector<KeywordEffect> effects, bool optional = false) { return {.kind = OperandKind::Keyword, .optional = optional, .keywords = std::move(effects)}; }
        inline OperandSpec keywords(std::vector<KeywordEffect> effects) { return {.kind = OperandKind::Keywords, .keywords = std::move(effects)}; }

    }   // namespace make
    
    namespace tmpl {

        inline TemplateOperand arg(std::uint8_t index) { return {.kind = TemplateKind::Arg, .index = index}; }
        inline TemplateOperand low24(std::uint8_t index) { return {.kind = TemplateKind::Arg, .index = index, .transform = Transform::Low24}; }
        inline TemplateOperand high8(std::uint8_t index) { return {.kind = TemplateKind::Arg, .index = index, .transform = Transform::High8}; }
        inline TemplateOperand num(std::int64_t value) { return {.kind = TemplateKind::Int, .value = value}; }
        inline TemplateOperand reg(std::int64_t number) { return {.kind = TemplateKind::Reg, .value = number}; }
        inline TemplateOperand name(std::string_view text) { return {.kind = TemplateKind::Name, .text = text}; }
        inline TemplateOperand kw(std::string_view text) { return {.kind = TemplateKind::Keyword, .text = text}; }
        inline TemplateOperand inverse_of(std::uint8_t index) { return {.kind = TemplateKind::InverseOf, .index = index}; }
        inline TemplateOperand local(std::uint8_t index) { return {.kind = TemplateKind::Local, .index = index}; }
        inline TemplateOperand mem(std::int64_t offset, std::uint8_t base_register) { return {.kind = TemplateKind::Mem, .value = offset, .index = base_register}; }

        inline TemplateInst inst(std::string_view mnemonic, std::vector<TemplateOperand> operands, std::int8_t label_before = -1) {
            return {.mnemonic = mnemonic, .operands = std::move(operands), .label_before = label_before};
        }
        inline TemplateInst label_only(std::int8_t label_number) { return {.mnemonic = {}, .operands = {}, .label_before = label_number}; }
        inline Case always(Body body) { return {.when = {}, .body = std::move(body)}; }

    }   // namespace tmpl

}   // namespace target_mod