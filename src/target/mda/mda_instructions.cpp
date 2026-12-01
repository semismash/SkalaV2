#include "mda_instructions.hpp"

// The MDA instruction table: what each instruction looks like in assembly (forms) and in bits (encoding).

namespace mda_mod {

using namespace target_mod;
using namespace target_mod::make;

namespace {

constexpr std::uint8_t OPC_RR = 0;
constexpr std::uint8_t OPC_NX = 1;
constexpr std::uint8_t OPC_RIA = 2;
constexpr std::uint8_t OPC_RIZ = 3;
constexpr std::uint8_t OPC_SX = 4;
constexpr std::uint8_t OPC_RX = 5;
constexpr std::uint8_t OPC_DIL = 6;
constexpr std::uint8_t OPC_DIZ = 7;

// funct sits at bits 5:3 for RR, NX and RX, and at bits 4:3 for the other types
constexpr BitRange FUNCT3 = {5, 3};
constexpr BitRange FUNCT2 = {4, 3};

Field rd_field() { return {.name = "rd", .bits = {{15, 13}}}; }
Field rs1_field() { return {.name = "rs1", .bits = {{12, 10}}}; }
Field rs2_field() { return {.name = "rs2", .bits = {{9, 7}}}; }
Field wb_field() { return {.name = "wb", .bits = {{6, 6}}}; }

Field unsigned_field(std::string_view name, std::vector<BitRange> bits) {
    return {.name = name, .bits = std::move(bits)};
}

Field signed_field(std::string_view name, std::vector<BitRange> bits) {
    return {.name = name, .bits = std::move(bits), .is_signed = true};
}

Field jump_offset(std::string_view name, std::vector<BitRange> bits) {      // signed, counted from the next instruction
    return {.name = name, .bits = std::move(bits), .is_signed = true, .pc_relative = true};
}

InstrDesc make_instr(std::string_view name, std::string_view mnemonic, std::string_view type, std::uint8_t opcode,
                     BitRange funct_bits, std::uint64_t funct, std::vector<Field> fields, std::vector<BitRange> reserved,
                     std::vector<Form> forms, std::uint8_t units = 1) {
    return {
        .name = name,
        .mnemonic = mnemonic,
        .encoding = {
            .type = type,
            .fixed = {{{2, 0}, opcode}, {funct_bits, funct}},
            .fields = std::move(fields),
            .reserved = std::move(reserved),
            .units = units,
        },
        .forms = std::move(forms),
    };
}

// add rd, rs1, rs2   or   add @na, rs1, rs2 (no write back, only the flags). WB = 1 when rd is written.
InstrDesc rr(std::string_view name, std::uint64_t funct) {
    return make_instr(name, name, "RR", OPC_RR, FUNCT3, funct,
        {rd_field(), rs1_field(), rs2_field(), wb_field()}, {},
        {
            {{reg("rd"), reg("rs1"), reg("rs2")}, {{"wb", 1}}},
            {{keyword({{"na", "wb", 0}}), reg("rs1"), reg("rs2")}, {}},
        });
}

// addi rd, rs1, imm   or   addi @na, rs1, imm. The 4-bit immediate is split around the WB bit: imm[3:1] = bits 9:7, imm[0] = bit 5.
InstrDesc ria(std::string_view name, std::uint64_t funct, bool signed_imm) {
    const std::vector<BitRange> imm_bits = {{9, 7}, {5, 5}};
    return make_instr(name, name, "RI-A", OPC_RIA, FUNCT2, funct,
        {rd_field(), rs1_field(), wb_field(), signed_imm ? signed_field("imm", imm_bits) : unsigned_field("imm", imm_bits)}, {},
        {
            {{reg("rd"), reg("rs1"), imm("imm")}, {{"wb", 1}}},
            {{keyword({{"na", "wb", 0}}), reg("rs1"), imm("imm")}, {}},
        });
}

const std::vector<KeywordEffect> JOF_NOINV = {{"noinv", "", 0}};
const std::vector<KeywordEffect> JOF_INV = {{"inv", "", 0}};

}   // namespace

std::vector<InstrDesc> mda_instruction_table() {
    std::vector<InstrDesc> t;

    t.push_back(rr("add", 0));
    t.push_back(rr("xor", 1));
    t.push_back(rr("shl", 2));
    t.push_back(rr("shr", 3));
    t.push_back(rr("cmp", 4));
    t.push_back(rr("cmpa", 5));
    t.push_back(rr("and", 6));
    t.push_back(rr("or", 7));

    t.push_back(ria("addi", 0, true));      // imm -8 to 7
    t.push_back(ria("xori", 1, true));      // imm -8 to 7 (-1 is a NOT)
    t.push_back(ria("shli", 2, false));     // shift 0 to 15
    t.push_back(ria("shri", 3, false));

    t.push_back(make_instr("lb", "lb", "RI-Z", OPC_RIZ, FUNCT2, 0,
        {rd_field(), rs1_field(), unsigned_field("offset", {{9, 5}})}, {},
        {{{reg("rd"), mem("offset", "rs1")}, {}}}));
    t.push_back(make_instr("lw", "lw", "RI-Z", OPC_RIZ, FUNCT2, 1,
        {rd_field(), rs1_field(), unsigned_field("offset", {{9, 5}})}, {},
        {{{reg("rd"), mem("offset", "rs1")}, {}}}));        // the hardware scales the offset by 4, the operand is the field
    t.push_back(make_instr("jrg", "jrg", "RI-Z", OPC_RIZ, FUNCT2, 2,
        {rd_field(), rs1_field(), signed_field("imm", {{9, 5}})}, {},
        {{{reg("rd"), reg("rs1"), imm("imm")}, {}}}));

    t.push_back(make_instr("lui", "lui", "DI-L", OPC_DIL, FUNCT2, 0,
        {rd_field(), unsigned_field("imm", {{12, 5}})}, {},
        {{{reg("rd"), imm("imm")}, {}}}));
    t.push_back(make_instr("lbi", "lbi", "DI-L", OPC_DIL, FUNCT2, 1,
        {rd_field(), unsigned_field("imm", {{12, 5}})}, {},
        {{{reg("rd"), imm("imm")}, {}}}));
    // lli takes two units: this one holds bits 23:16 of the constant, the suffix halfword after it holds bits 15:0
    t.push_back(make_instr("lli", "lli", "DI-L", OPC_DIL, FUNCT2, 3,
        {rd_field(), {.name = "imm", .bits = {{12, 5}}, .suffix_bits = 16}}, {},
        {{{reg("rd"), imm("imm")}, {}}}, 2));

    t.push_back(make_instr("jmp", "jmp", "DI-Z", OPC_DIZ, FUNCT2, 0,
        {rd_field(), jump_offset("offset", {{12, 5}})}, {},
        {{{reg("rd"), label("offset")}, {}}}));             // target = PC + 1 + offset, rd = PC + 1
    t.push_back(make_instr("pull", "pull", "DI-Z", OPC_DIZ, FUNCT2, 1,
        {rd_field(), unsigned_field("shift", {{9, 5}})}, {{12, 10}},
        {{{reg("rd"), imm("shift")}, {}}}));
    // rpin rd, #pin, @level|@event|@event_clr   or   rpin rd, @pend|@pend_clr (the pin field is ignored, left 0)
    t.push_back(make_instr("rpin", "rpin", "DI-Z", OPC_DIZ, FUNCT2, 3,
        {rd_field(), unsigned_field("pin", {{12, 8}}), unsigned_field("mode", {{7, 5}})}, {},
        {
            {{reg("rd"), pin("pin"), keyword({{"level", "mode", 0}, {"event", "mode", 1}, {"event_clr", "mode", 2}})}, {}},
            {{reg("rd"), keyword({{"pend", "mode", 3}, {"pend_clr", "mode", 4}})}, {}},
        }));

    t.push_back(make_instr("inp", "inp", "NX", OPC_NX, FUNCT3, 0,
        {{.name = "count", .bits = {{10, 6}}, .bias = 1}}, {{15, 11}},
        {{{imm("count")}, {}}}));                           // count 1 to 32, stored minus 1
    t.push_back(make_instr("outp", "outp", "NX", OPC_NX, FUNCT3, 1,
        {{.name = "count", .bits = {{10, 6}}, .bias = 1}}, {{15, 11}},
        {{{imm("count")}, {}}}));
    t.push_back(make_instr("jnl", "jnl", "NX", OPC_NX, FUNCT3, 2,
        {{.name = "offset", .bits = {{15, 6}}, .is_signed = true, .pc_relative = true, .wraps = true}}, {},
        {{{label("offset")}, {}}}));                        // wraps around the instruction memory, offset 0 is the nop
    t.push_back(make_instr("jof", "jof", "NX", OPC_NX, FUNCT3, 3,
        {unsigned_field("flag", {{15, 12}}), jump_offset("offset", {{11, 6}})}, {},
        {{{named("flags", "flag"), keyword(JOF_NOINV, true), label("offset")}, {}}}));   // jumps if the flag is set
    t.push_back(make_instr("dl", "dl", "NX", OPC_NX, FUNCT3, 4,
        {unsigned_field("imm", {{15, 6}})}, {},
        {{{imm("imm")}, {}}}));
    t.push_back(make_instr("flg", "flg", "NX", OPC_NX, FUNCT3, 6,
        {unsigned_field("ack_err", {{6, 6}}), unsigned_field("ack_ovr", {{7, 7}}), unsigned_field("ack_msgn", {{8, 8}}),
         unsigned_field("ack_msgp", {{9, 9}}), unsigned_field("ring_next", {{10, 10}}), unsigned_field("ring_prev", {{11, 11}})},
        {{15, 12}},
        {{{keywords({{"ack_err", "ack_err", 1}, {"ack_ovr", "ack_ovr", 1}, {"ack_msgn", "ack_msgn", 1},
                     {"ack_msgp", "ack_msgp", 1}, {"ring_next", "ring_next", 1}, {"ring_prev", "ring_prev", 1}})}, {}}}));
    // the inverted variant of jof: jumps if the flag is clear
    t.push_back(make_instr("jof_inv", "jof", "NX", OPC_NX, FUNCT3, 7,
        {unsigned_field("flag", {{15, 12}}), jump_offset("offset", {{11, 6}})}, {},
        {{{named("flags", "flag"), keyword(JOF_INV), label("offset")}, {}}}));

    // joc rs1, @any|@none, label (any/none of the flags selected by the mask in rs1 are set)
    t.push_back(make_instr("joc_any", "joc", "RX", OPC_RX, FUNCT3, 0,
        {rs1_field(), unsigned_field("inv", {{15, 15}}), jump_offset("offset", {{14, 13}, {9, 6}})}, {},
        {{{reg("rs1"), keyword({{"any", "inv", 0}, {"none", "inv", 1}}), label("offset")}, {}}}));
    t.push_back(make_instr("push", "push", "RX", OPC_RX, FUNCT3, 1,
        {rs1_field(), unsigned_field("shift", {{13, 13}, {9, 6}})}, {{15, 14}},
        {{{reg("rs1"), imm("shift")}, {}}}));
    // joc rs1, @all|@notall, label
    t.push_back(make_instr("joc_all", "joc", "RX", OPC_RX, FUNCT3, 2,
        {rs1_field(), unsigned_field("inv", {{15, 15}}), jump_offset("offset", {{14, 13}, {9, 6}})}, {},
        {{{reg("rs1"), keyword({{"all", "inv", 0}, {"notall", "inv", 1}}), label("offset")}, {}}}));
    t.push_back(make_instr("wpin", "wpin", "RX", OPC_RX, FUNCT3, 3,
        {rs1_field(), unsigned_field("pin", {{13, 13}, {9, 6}})}, {{15, 14}},
        {{{reg("rs1"), pin("pin")}, {}}}));
    t.push_back(make_instr("dlrg", "dlrg", "RX", OPC_RX, FUNCT3, 4,
        {rs1_field(), unsigned_field("imm", {{15, 13}, {9, 6}})}, {},
        {{{reg("rs1"), imm("imm")}, {}}}));
    // waitev rs1, then any of @any|@all, @set|@clear, @consume. Left out means @any, @set and not consumed.
    t.push_back(make_instr("waitev", "waitev", "RX", OPC_RX, FUNCT3, 6,
        {rs1_field(), unsigned_field("all", {{6, 6}}), unsigned_field("clear", {{7, 7}}), unsigned_field("consume", {{8, 8}})},
        {{9, 9}, {15, 13}},
        {{{reg("rs1"), keywords({{"any", "all", 0}, {"all", "all", 1}, {"set", "clear", 0}, {"clear", "clear", 1},
                                 {"consume", "consume", 1}})}, {}}}));
    t.push_back(make_instr("cfg", "cfg", "RX", OPC_RX, FUNCT3, 7,
        {rs1_field(), unsigned_field("target", {{8, 6}})}, {{9, 9}, {15, 13}},
        {{{named("cfg_targets", "target", '#'), reg("rs1")}, {}}}));

    t.push_back(make_instr("sb", "sb", "SX", OPC_SX, FUNCT2, 0,
        {rs1_field(), rs2_field(), unsigned_field("offset", {{15, 13}, {6, 5}})}, {},
        {{{reg("rs2"), mem("offset", "rs1")}, {}}}));
    t.push_back(make_instr("sw", "sw", "SX", OPC_SX, FUNCT2, 1,
        {rs1_field(), rs2_field(), unsigned_field("offset", {{15, 13}, {6, 5}})}, {},
        {{{reg("rs2"), mem("offset", "rs1")}, {}}}));

    return t;
}

}   // namespace mda_mod