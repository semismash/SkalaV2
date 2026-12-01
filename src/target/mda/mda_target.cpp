#include "mda_target.hpp"

#include "mda_instructions.hpp"

namespace mda_mod {

using namespace target_mod;
namespace tm = target_mod::tmpl;

namespace {

constexpr std::int64_t RSP = 0;     // r0, stack and data pointer
constexpr std::int64_t RAD = 1;     // r1, return address

Vocabulary make_vocabulary() {
    Vocabulary v;

    v.registers = {
        {"r0", 0}, {"r1", 1}, {"r2", 2}, {"r3", 3}, {"r4", 4}, {"r5", 5}, {"r6", 6}, {"r7", 7},
        {"rsp", 0}, {"rad", 1}, {"ra0", 2}, {"ra1", 3}, {"rt0", 4}, {"rt1", 5}, {"rs0", 6}, {"rs1", 7},
    };

    v.groups = {
        {"flags", {
            {"Z", 0}, {"N", 1}, {"C", 2},
            {"ERR", 3}, {"ERRC0", 4}, {"ERRC1", 5}, {"ERRC2", 6},
            {"ISR_RDY", 7}, {"OSR_EMPTY", 8},
            {"MSG_N", 9}, {"MSG_P", 10},
            {"PE", 11}, {"OVR", 12}, {"TMR", 13},
        }},
        {"cfg_targets", {
            {"PIN", 0}, {"WATCH", 1}, {"ENG_DIV", 2}, {"ENG_CTL", 3}, {"ENG_ABORT", 4}, {"TMR", 5},
        }},
    };

    v.constants = {
        {"M_Z", 1 << 0}, {"M_N", 1 << 1}, {"M_C", 1 << 2},
        {"M_ERR", 1 << 3}, {"M_ERRC0", 1 << 4}, {"M_ERRC1", 1 << 5}, {"M_ERRC2", 1 << 6},
        {"M_ISR_RDY", 1 << 7}, {"M_OSR_EMPTY", 1 << 8},
        {"M_MSG_N", 1 << 9}, {"M_MSG_P", 1 << 10},
        {"M_PE", 1 << 11}, {"M_OVR", 1 << 12}, {"M_TMR", 1 << 13},
    };

    v.inverse_keywords = {{"inv", "noinv"}, {"all", "notall"}, {"any", "none"}};
    return v;
}

// Operands of a call are numbered from 0: in "$sub rd, rs1, rs2" rd is arg 0 and rs2 is arg 2.

// Compare and branch: "$beq rs1, rs2, label" is "cmp @na, rs1, rs2" then "jof Z, label". Near form: a plain jof. Far form: the
// inverted condition jumps over a jnl to the label.
PseudoDesc compare_branch(std::string_view name, std::string_view compare, bool swap, std::string_view flag, bool inverted) {
    const std::uint8_t first = swap ? 1 : 0;
    const std::uint8_t second = swap ? 0 : 1;

    std::vector<TemplateOperand> near_jump = {tm::name(flag)};
    std::vector<TemplateOperand> far_jump = {tm::name(flag)};
    if (inverted) {
        near_jump.push_back(tm::kw("inv"));
    } else {
        far_jump.push_back(tm::kw("inv"));      // far: the OPPOSITE condition jumps over the jnl
    }
    near_jump.push_back(tm::arg(2));
    far_jump.push_back(tm::local(0));

    const TemplateInst cmp = tm::inst(compare, {tm::kw("na"), tm::arg(first), tm::arg(second)});
    return {
        .name = name,
        .operands = {make::reg("rs1"), make::reg("rs2"), make::label("target")},
        .cases = {},
        .forms = {
            {cmp, tm::inst("jof", near_jump)},
            {cmp, tm::inst("jof", far_jump), tm::inst("jnl", {tm::arg(2)}), tm::label_only(0)},
        },
    };
}

PseudoDesc zero_branch(std::string_view name, bool inverted) {
    std::vector<TemplateOperand> near_jump = {tm::name("Z")};
    std::vector<TemplateOperand> far_jump = {tm::name("Z")};
    if (inverted) {
        near_jump.push_back(tm::kw("inv"));
    } else {
        far_jump.push_back(tm::kw("inv"));
    }
    near_jump.push_back(tm::arg(1));
    far_jump.push_back(tm::local(0));

    const TemplateInst test = tm::inst("addi", {tm::kw("na"), tm::arg(0), tm::num(0)});
    return {
        .name = name,
        .operands = {make::reg("rs"), make::label("target")},
        .cases = {},
        .forms = {
            {test, tm::inst("jof", near_jump)},
            {test, tm::inst("jof", far_jump), tm::inst("jnl", {tm::arg(1)}), tm::label_only(0)},
        },
    };
}

std::vector<PseudoDesc> make_pseudos() {
    std::vector<PseudoDesc> p;

    p.push_back({.name = "$nop", .operands = {},
        .cases = {tm::always({tm::inst("jnl", {tm::local(0)}), tm::label_only(0)})}});

    p.push_back({.name = "$mv", .operands = {make::reg("rd"), make::reg("rs1")},
        .cases = {tm::always({tm::inst("addi", {tm::arg(0), tm::arg(1), tm::num(0)})})}});

    p.push_back({.name = "$not", .operands = {make::reg("rd"), make::reg("rs1")},
        .cases = {tm::always({tm::inst("xori", {tm::arg(0), tm::arg(1), tm::num(-1)})})}});

    p.push_back({.name = "$neg", .operands = {make::reg("rd"), make::reg("rs1")},
        .cases = {tm::always({
            tm::inst("xori", {tm::arg(0), tm::arg(1), tm::num(-1)}),
            tm::inst("addi", {tm::arg(0), tm::arg(0), tm::num(1)}),
        })}});

    p.push_back({.name = "$sub", .operands = {make::reg("rd"), make::reg("rs1"), make::reg("rs2")},
        .cases = {
            {{.kind = CondKind::AllArgsEqual, .a = 0, .b = 1, .c = 2},
                {tm::inst("xor", {tm::arg(0), tm::arg(0), tm::arg(0)})}},
            {{.kind = CondKind::ArgsEqual, .a = 0, .b = 2},
                {tm::inst("xori", {tm::arg(0), tm::arg(0), tm::num(-1)}),
                 tm::inst("add", {tm::arg(0), tm::arg(0), tm::arg(1)}),
                 tm::inst("addi", {tm::arg(0), tm::arg(0), tm::num(1)})}},
            tm::always({tm::inst("xori", {tm::arg(0), tm::arg(1), tm::num(-1)}),
                        tm::inst("add", {tm::arg(0), tm::arg(0), tm::arg(2)}),
                        tm::inst("xori", {tm::arg(0), tm::arg(0), tm::num(-1)})}),
        }});

    // a label always uses lli, so the size never depends on where the label ends up
    p.push_back({.name = "$li", .operands = {make::reg("rd"), make::imm("imm", ValueRange{-(std::int64_t{1} << 31), (std::int64_t{1} << 32) - 1})},
        .cases = {
            {{.kind = CondKind::ConstantInRange, .a = 1, .lo = 0, .hi = 255},
                {tm::inst("lbi", {tm::arg(0), tm::arg(1)})}},
            {{.kind = CondKind::LabelOrConstantInRange, .a = 1, .lo = 0, .hi = 0xFFFFFF},
                {tm::inst("lli", {tm::arg(0), tm::arg(1)})}},
            // 32 bits: lli sets the low 24 and zero extends, so it comes first, then lui sets the top 8
            tm::always({tm::inst("lli", {tm::arg(0), tm::low24(1)}),
                        tm::inst("lui", {tm::arg(0), tm::high8(1)})}),
        }});

    p.push_back({.name = "$spush", .operands = {make::reg("rs")},
        .cases = {tm::always({
            tm::inst("addi", {tm::reg(RSP), tm::reg(RSP), tm::num(-4)}),
            tm::inst("sw", {tm::arg(0), tm::mem(0, RSP)}),
        })}});

    p.push_back({.name = "$spop", .operands = {make::reg("rd")},
        .cases = {tm::always({
            tm::inst("lw", {tm::arg(0), tm::mem(0, RSP)}),
            tm::inst("addi", {tm::reg(RSP), tm::reg(RSP), tm::num(4)}),
        })}});

    p.push_back({.name = "$ret", .operands = {},
        .cases = {tm::always({tm::inst("jrg", {tm::reg(RAD), tm::reg(RAD), tm::num(0)})})}});

    // $call label: jmp when the label is within 8 signed bits, otherwise load the address and jump through the register
    p.push_back({.name = "$call", .operands = {make::label("target")},
        .forms = {
            {tm::inst("jmp", {tm::reg(RAD), tm::arg(0)})},
            {tm::inst("lli", {tm::reg(RAD), tm::arg(0)}), tm::inst("jrg", {tm::reg(RAD), tm::reg(RAD), tm::num(0)})},
        }});

    p.push_back({.name = "$halt", .operands = {},
        .cases = {tm::always({tm::inst("jnl", {tm::local(0)}, 0)})}});

    // $park rt: sleep until a doorbell rings, go back to sleep if woken for no reason. 0x600 is M_MSG_N | M_MSG_P.
    p.push_back({.name = "$park", .operands = {make::reg("rt")},
        .cases = {tm::always({
            tm::inst("lli", {tm::arg(0), tm::num(0x600)}),
            tm::inst("waitev", {tm::arg(0), tm::kw("any"), tm::kw("set"), tm::kw("consume")}, 0),
            tm::inst("jnl", {tm::local(0)}),
        })}});

    p.push_back({.name = "$jof",
        .operands = {make::named("flags", "flag"), make::keyword({{"inv", "", 0}, {"noinv", "", 0}}), make::label("target")},
        .forms = {
            {tm::inst("jof", {tm::arg(0), tm::arg(1), tm::arg(2)})},
            {tm::inst("jof", {tm::arg(0), tm::inverse_of(1), tm::local(0)}), tm::inst("jnl", {tm::arg(2)}), tm::label_only(0)},
        }});

    p.push_back({.name = "$joc",
        .operands = {make::reg("rs1"),
                     make::keyword({{"all", "", 0}, {"any", "", 0}, {"none", "", 0}, {"notall", "", 0}}),
                     make::label("target")},
        .forms = {
            {tm::inst("joc", {tm::arg(0), tm::arg(1), tm::arg(2)})},
            {tm::inst("joc", {tm::arg(0), tm::inverse_of(1), tm::local(0)}), tm::inst("jnl", {tm::arg(2)}), tm::label_only(0)},
        }});

    p.push_back(compare_branch("$beq", "cmp", false, "Z", false));
    p.push_back(compare_branch("$bne", "cmp", false, "Z", true));
    p.push_back(compare_branch("$bltu", "cmp", false, "N", false));
    p.push_back(compare_branch("$bgeu", "cmp", false, "N", true));
    p.push_back(compare_branch("$bgtu", "cmp", true, "N", false));
    p.push_back(compare_branch("$bleu", "cmp", true, "N", true));
    p.push_back(compare_branch("$blt", "cmpa", false, "N", false));
    p.push_back(compare_branch("$bge", "cmpa", false, "N", true));
    p.push_back(compare_branch("$bgt", "cmpa", true, "N", false));
    p.push_back(compare_branch("$ble", "cmpa", true, "N", true));
    p.push_back(zero_branch("$beqz", false));
    p.push_back(zero_branch("$bnez", true));

    // $waitp is not here: its expansion is marked TENTATIVE in Assembly.md and depends on the watcher packing.
    return p;
}

std::vector<DirectiveDesc> make_directives() {
    std::vector<DirectiveDesc> d = standard_directives();

    d.push_back({{".mda"}, DirectiveAction::RequireHeader, Phase::Frontend, ArgShape::None, 0, {}});

    d.push_back({{".entry0"}, DirectiveAction::PlaceMarker, Phase::Frontend, ArgShape::None, 0, {SectionKind::Text}});
    d.push_back({{".entry1"}, DirectiveAction::PlaceMarker, Phase::Frontend, ArgShape::None, 1, {SectionKind::Text}});
    d.push_back({{".entry2"}, DirectiveAction::PlaceMarker, Phase::Frontend, ArgShape::None, 2, {SectionKind::Text}});
    return d;
}

MemoryModel make_memory() {
    MemoryModel m;
    m.memories = {
        {.name = "IMEM", .unit_bits = 16, .size_units = 1024, .holds_code = true, .pad_units = 1},
        {.name = "DMEM", .unit_bits = 8, .size_units = 1024, .holds_code = false, .pad_units = 4},
    };
    m.sections = {
        {SectionKind::Text, "IMEM"},
        {SectionKind::Data, "DMEM"},
        {SectionKind::Rodata, "DMEM"},
        {SectionKind::Bss, "DMEM"},
    };
    m.byte_order = ByteOrder::Little;
    return m;
}

Target build_target() {
    Target t;
    t.name = "mda";
    t.instructions = mda_instruction_table();
    t.pseudos = make_pseudos();
    t.vocabulary = make_vocabulary();
    t.directives = make_directives();
    t.memory = make_memory();
    t.required_markers = {{0, ".entry0"}, {1, ".entry1"}, {2, ".entry2"}};
    return t;
}

}   // namespace

const Target& mda_target() {
    static const Target target = build_target();
    return target;
}

}   // namespace mda_mod