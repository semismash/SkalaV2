#include "mda_instructions.hpp"

#include <utility>

#include "mda_dsl.hpp"
#include "mda_target.hpp"

namespace mda_mod {

    namespace {

        using namespace target_mod;
        using namespace dsl;

        // opcode (word bits 2:0) of each instruction type, see isa.yaml
        constexpr uint64_t OPCODE_RR = 0, OPCODE_NX = 1, OPCODE_RI_A = 2, OPCODE_RI_Z = 3;
        constexpr uint64_t OPCODE_SX = 4, OPCODE_RX = 5, OPCODE_DI_L = 6, OPCODE_DI_Z = 7;

        // opcode + funct, RR / NX / RX have a 3 bit funct (5:3), the other types a 2 bit funct (4:3)
        std::vector<EncPattern> header_funct3(uint64_t opcode, uint64_t funct) {
            return {fixed(bits(2, 0), opcode), fixed(bits(5, 3), funct)};
        }
        std::vector<EncPattern> header_funct2(uint64_t opcode, uint64_t funct) {
            return {fixed(bits(2, 0), opcode), fixed(bits(4, 3), funct)};
        }

        std::vector<EncPattern> join(std::vector<EncPattern> first, std::vector<EncPattern> second) {
            for (EncPattern& piece : second) { first.push_back(std::move(piece)); }
            return first;
        }

        // the register fields are in the same place in every type that has them
        EncPattern enc_rd()  { return field_u(F_RD,  {bits(15, 13)}); }
        EncPattern enc_rs1() { return field_u(F_RS1, {bits(12, 10)}); }
        EncPattern enc_rs2() { return field_u(F_RS2, {bits(9, 7)}); }

        TokenPattern reg(FieldID field) { return group(GRP_REGISTER, field); }

        // <---------- RR and RI-A: the WB bit gives every instruction two source forms ---------->

        // add rd, rs1, rs2        (WB = 1)
        // add @na, rs1, rs2       (WB = 0, the rd bits are 0)
        void add_rr(std::vector<InstructionSpec>& out, InstructionID id, InstructionID id_na, KeywordID mnemonic, uint64_t funct) {
            out.push_back({id,
                {kw(mnemonic), reg(F_RD), comma(), reg(F_RS1), comma(), reg(F_RS2)},
                join(header_funct3(OPCODE_RR, funct), {fixed(bit(6), 1), enc_rd(), enc_rs1(), enc_rs2()})});
            out.push_back({id_na,
                {kw(mnemonic), kw(KW_MOD_NA), comma(), reg(F_RS1), comma(), reg(F_RS2)},
                join(header_funct3(OPCODE_RR, funct), {fixed(bit(6), 0), fixed(bits(15, 13), 0), enc_rs1(), enc_rs2()})});
        }

        // addi rd, rs1, imm       the 4 bit imm is split over word bits 9:7 and 5 because WB sits at bit 6
        void add_ri_a(std::vector<InstructionSpec>& out, InstructionID id, InstructionID id_na, KeywordID mnemonic, uint64_t funct, bool is_signed) {
            const std::vector<EncRange> imm_ranges = {bits(9, 7), bit(5)};
            const EncPattern imm = is_signed ? field_s(F_IMM, imm_ranges) : field_u(F_IMM, imm_ranges);
            out.push_back({id,
                {kw(mnemonic), reg(F_RD), comma(), reg(F_RS1), comma(), value(F_IMM)},
                join(header_funct2(OPCODE_RI_A, funct), {fixed(bit(6), 1), enc_rd(), enc_rs1(), imm})});
            out.push_back({id_na,
                {kw(mnemonic), kw(KW_MOD_NA), comma(), reg(F_RS1), comma(), value(F_IMM)},
                join(header_funct2(OPCODE_RI_A, funct), {fixed(bit(6), 0), fixed(bits(15, 13), 0), enc_rs1(), imm})});
        }

        // <---------- memory ---------->

        // lb rd, offset(rs1)   (lw is the same with another funct, the offset is in words and scaled by the hardware)
        void add_load(std::vector<InstructionSpec>& out, InstructionID id, KeywordID mnemonic, uint64_t funct) {
            out.push_back({id,
                {kw(mnemonic), reg(F_RD), comma(), value(F_OFFSET), punct("("), reg(F_RS1), punct(")")},
                join(header_funct2(OPCODE_RI_Z, funct), {enc_rd(), enc_rs1(), field_u(F_OFFSET, {bits(9, 5)})})});
        }

        // sb rs2, offset(rs1)
        void add_store(std::vector<InstructionSpec>& out, InstructionID id, KeywordID mnemonic, uint64_t funct) {
            out.push_back({id,
                {kw(mnemonic), reg(F_RS2), comma(), value(F_OFFSET), punct("("), reg(F_RS1), punct(")")},
                join(header_funct2(OPCODE_SX, funct), {enc_rs1(), enc_rs2(), field_u(F_OFFSET, {bits(15, 13), bits(6, 5)})})});
        }

        // <---------- conditional jumps ---------->

        // jof flag, label  /  jof flag, @noinv, label  /  jof flag, @inv, label
        // The plain and the @noinv form share an encoding (funct 3), @inv is funct 7.
        void add_jof(std::vector<InstructionSpec>& out) {
            const std::vector<EncRange> offset_ranges = {bits(11, 6)};
            auto encoding = [&](uint64_t funct) {
                return join(header_funct3(OPCODE_NX, funct), {field_u(F_FLAG, {bits(15, 12)}), field_pc_relative(F_OFFSET, offset_ranges)});
            };
            out.push_back({I_JOF,
                {kw(KW_JOF), group(GRP_FLAG, F_FLAG), comma(), value(F_OFFSET)}, encoding(3)});
            out.push_back({I_JOF_NOINV,
                {kw(KW_JOF), group(GRP_FLAG, F_FLAG), comma(), kw(KW_MOD_NOINV), comma(), value(F_OFFSET)}, encoding(3)});
            out.push_back({I_JOF_INV,
                {kw(KW_JOF), group(GRP_FLAG, F_FLAG), comma(), kw(KW_MOD_INV), comma(), value(F_OFFSET)}, encoding(7)});
        }

        // joc rs1, @any|@none|@all|@notall, label
        // any/none are funct 0 and all/notall funct 2, the "n" forms set the inv bit (15)
        void add_joc(std::vector<InstructionSpec>& out, InstructionID id, KeywordID mode, uint64_t funct, uint64_t inv) {
            out.push_back({id,
                {kw(KW_JOC), reg(F_RS1), comma(), kw(mode), comma(), value(F_OFFSET)},
                join(header_funct3(OPCODE_RX, funct), {enc_rs1(), fixed(bit(15), inv), field_pc_relative(F_OFFSET, {bits(14, 13), bits(9, 6)})})});
        }

        // joz rs1, label  /  joz rs1, @noinv, label  /  joz rs1, @inv, label
        void add_joz(std::vector<InstructionSpec>& out) {
            auto encoding = [&](uint64_t inv) {
                return join(header_funct3(OPCODE_RX, 5), {enc_rs1(), fixed(bit(15), inv), field_pc_relative(F_OFFSET, {bits(14, 13), bits(9, 6)})});
            };
            out.push_back({I_JOZ,
                {kw(KW_JOZ), reg(F_RS1), comma(), value(F_OFFSET)}, encoding(0)});
            out.push_back({I_JOZ_NOINV,
                {kw(KW_JOZ), reg(F_RS1), comma(), kw(KW_MOD_NOINV), comma(), value(F_OFFSET)}, encoding(0)});
            out.push_back({I_JOZ_INV,
                {kw(KW_JOZ), reg(F_RS1), comma(), kw(KW_MOD_INV), comma(), value(F_OFFSET)}, encoding(1)});
        }

        // <---------- waitev ---------->

        // waitev rs1, @any|@all, @set|@clear [, @consume] [, delay]   -> 16 source forms
        void add_waitev(std::vector<InstructionSpec>& out) {
            for (int all = 0; all < 2; ++all) {
                for (int clear = 0; clear < 2; ++clear) {
                    for (int consume = 0; consume < 2; ++consume) {
                        for (int has_delay = 0; has_delay < 2; ++has_delay) {
                            std::vector<TokenPattern> tokens = {
                                kw(KW_WAITEV), reg(F_RS1), comma(),
                                kw(all ? KW_MOD_ALL : KW_MOD_ANY), comma(),
                                kw(clear ? KW_MOD_CLEAR : KW_MOD_SET)
                            };
                            if (consume) { tokens.push_back(comma()); tokens.push_back(kw(KW_MOD_CONSUME)); }
                            if (has_delay) { tokens.push_back(comma()); tokens.push_back(value(F_DELAY)); }

                            std::vector<EncPattern> encoding = join(header_funct3(OPCODE_RX, 6), {
                                enc_rs1(),
                                fixed(bit(6), static_cast<uint64_t>(all)),
                                fixed(bit(7), static_cast<uint64_t>(clear)),
                                fixed(bit(8), static_cast<uint64_t>(consume)),
                            });
                            // without a written delay the delay bits (15:13 and 9) are simply left at 0
                            if (has_delay) { encoding.push_back(field_u(F_DELAY, {bits(15, 13), bit(9)})); }

                            out.push_back({waitev_id(all, clear, consume, has_delay), std::move(tokens), std::move(encoding)});
                        }
                    }
                }
            }
        }

        // <---------- flg ---------->

        // flg @ack_err, @ack_ovr ...   one to six keywords, in any order. Every keyword is its own field, but all of them encode into
        // word bits 11:6, so the encoder has to OR pieces that overlap (the keyword values are the single bit masks 1, 2, 4 ... 32).
        void add_flg(std::vector<InstructionSpec>& out) {
            const FieldID ack_fields[6] = {F_ACK_0, F_ACK_1, F_ACK_2, F_ACK_3, F_ACK_4, F_ACK_5};
            for (int count = 1; count <= 6; ++count) {
                std::vector<TokenPattern> tokens = {kw(KW_FLG)};
                std::vector<EncPattern> encoding = header_funct3(OPCODE_NX, 6);
                for (int index = 0; index < count; ++index) {
                    if (index > 0) { tokens.push_back(comma()); }
                    tokens.push_back(group(GRP_FLG_ACK, ack_fields[index]));
                    encoding.push_back(field_u(ack_fields[index], {bits(11, 6)}));
                }
                out.push_back({static_cast<InstructionID>(I_FLG1 + count - 1), std::move(tokens), std::move(encoding)});
            }
        }

    }

    std::vector<InstructionSpec> mda_instruction_specs() {
        std::vector<InstructionSpec> specs;

        // RR (opcode 0)
        add_rr(specs, I_ADD,  I_ADD_NA,  KW_ADD,  0);
        add_rr(specs, I_XOR,  I_XOR_NA,  KW_XOR,  1);
        add_rr(specs, I_SHL,  I_SHL_NA,  KW_SHL,  2);
        add_rr(specs, I_SHR,  I_SHR_NA,  KW_SHR,  3);
        add_rr(specs, I_CMP,  I_CMP_NA,  KW_CMP,  4);
        add_rr(specs, I_CMPA, I_CMPA_NA, KW_CMPA, 5);
        add_rr(specs, I_AND,  I_AND_NA,  KW_AND,  6);
        add_rr(specs, I_OR,   I_OR_NA,   KW_OR,   7);

        // RI-A (opcode 2), addi and xori take a signed immediate, the shifts an unsigned one
        add_ri_a(specs, I_ADDI, I_ADDI_NA, KW_ADDI, 0, true);
        add_ri_a(specs, I_XORI, I_XORI_NA, KW_XORI, 1, true);
        add_ri_a(specs, I_SHLI, I_SHLI_NA, KW_SHLI, 2, false);
        add_ri_a(specs, I_SHRI, I_SHRI_NA, KW_SHRI, 3, false);

        // RI-Z (opcode 3)
        add_load(specs, I_LB, KW_LB, 0);
        add_load(specs, I_LW, KW_LW, 1);
        specs.push_back({I_JRG,
            {kw(KW_JRG), reg(F_RD), comma(), reg(F_RS1), comma(), value(F_IMM)},
            join(header_funct2(OPCODE_RI_Z, 2), {enc_rd(), enc_rs1(), field_s(F_IMM, {bits(9, 5)})})});

        // SX (opcode 4)
        add_store(specs, I_SB, KW_SB, 0);
        add_store(specs, I_SW, KW_SW, 1);

        // DI-L (opcode 6)
        specs.push_back({I_LUI,
            {kw(KW_LUI), reg(F_RD), comma(), value(F_IMM)},
            join(header_funct2(OPCODE_DI_L, 0), {enc_rd(), field_u(F_IMM, {bits(12, 5)})})});
        specs.push_back({I_LBI,
            {kw(KW_LBI), reg(F_RD), comma(), value(F_IMM)},
            join(header_funct2(OPCODE_DI_L, 1), {enc_rd(), field_u(F_IMM, {bits(12, 5)})})});
        // lli is a pseudo (PS_LLI) that expands to these two. They have no source pattern, so they can never be matched from source.
        specs.push_back({I_LLI_HEAD, {},
            join(header_funct2(OPCODE_DI_L, 3), {enc_rd(), field_u(F_IMM, {bits(12, 5)})})});
        specs.push_back({I_LLI_SUFFIX, {},
            {field_u(F_SUFFIX, {bits(15, 0)})}});
        // lbi with the 8 bit immediate split as {mode[2:0], pin[4:0]}: the fixed bits of $waitp's watcher arm word
        specs.push_back({I_LBI_WATCH, {},
            join(header_funct2(OPCODE_DI_L, 1), {enc_rd(), field_u(F_MODE, {bits(12, 10)}), field_u(F_PIN, {bits(9, 5)})})});

        // DI-Z (opcode 7)
        specs.push_back({I_JMP,
            {kw(KW_JMP), reg(F_RD), comma(), value(F_OFFSET)},
            join(header_funct2(OPCODE_DI_Z, 0), {enc_rd(), field_pc_relative(F_OFFSET, {bits(12, 5)})})});
        specs.push_back({I_PULL,
            {kw(KW_PULL), reg(F_RD), comma(), value(F_SHIFT)},
            join(header_funct2(OPCODE_DI_Z, 1), {enc_rd(), field_u(F_SHIFT, {bits(9, 5)})})});
        // rpin rd, #pin, @level|@event|@event_clr
        specs.push_back({I_RPIN,
            {kw(KW_RPIN), reg(F_RD), comma(), punct("#"), value(F_PIN), comma(), group(GRP_RPIN_LEVEL_MODE, F_MODE)},
            join(header_funct2(OPCODE_DI_Z, 3), {enc_rd(), field_u(F_PIN, {bits(12, 8)}), field_u(F_MODE, {bits(7, 5)})})});
        // rpin rd, @pend|@pend_clr      (no pin operand, the pin field is ignored by the hardware and written as 0)
        specs.push_back({I_RPIN_PEND,
            {kw(KW_RPIN), reg(F_RD), comma(), group(GRP_RPIN_PEND_MODE, F_MODE)},
            join(header_funct2(OPCODE_DI_Z, 3), {enc_rd(), fixed(bits(12, 8), 0), field_u(F_MODE, {bits(7, 5)})})});

        // NX (opcode 1)
        specs.push_back({I_INP,
            {kw(KW_INP), value(F_COUNT)},
            join(header_funct3(OPCODE_NX, 0), {field_biased(F_COUNT, {bits(10, 6)}, 1)})});
        specs.push_back({I_OUTP,
            {kw(KW_OUTP), value(F_COUNT)},
            join(header_funct3(OPCODE_NX, 1), {field_biased(F_COUNT, {bits(10, 6)}, 1)})});
        // jnl wraps around the instruction memory, so every address is reachable
        specs.push_back({I_JNL,
            {kw(KW_JNL), value(F_OFFSET)},
            join(header_funct3(OPCODE_NX, 2), {field_pc_relative(F_OFFSET, {bits(15, 6)}, true)})});
        add_jof(specs);
        specs.push_back({I_DL,
            {kw(KW_DL), value(F_IMM)},
            join(header_funct3(OPCODE_NX, 4), {field_u(F_IMM, {bits(15, 6)})})});
        add_flg(specs);

        // RX (opcode 5)
        add_joc(specs, I_JOC_ANY,    KW_MOD_ANY,    0, 0);
        add_joc(specs, I_JOC_NONE,   KW_MOD_NONE,   0, 1);
        add_joc(specs, I_JOC_ALL,    KW_MOD_ALL,    2, 0);
        add_joc(specs, I_JOC_NOTALL, KW_MOD_NOTALL, 2, 1);
        specs.push_back({I_PUSH,
            {kw(KW_PUSH), reg(F_RS1), comma(), value(F_SHIFT)},
            join(header_funct3(OPCODE_RX, 1), {enc_rs1(), field_u(F_SHIFT, {bit(13), bits(9, 6)})})});
        specs.push_back({I_WPIN,
            {kw(KW_WPIN), reg(F_RS1), comma(), punct("#"), value(F_PIN)},
            join(header_funct3(OPCODE_RX, 3), {enc_rs1(), field_u(F_PIN, {bit(13), bits(9, 6)})})});
        specs.push_back({I_DLRG,
            {kw(KW_DLRG), reg(F_RS1), comma(), value(F_IMM)},
            join(header_funct3(OPCODE_RX, 4), {enc_rs1(), field_u(F_IMM, {bits(15, 13), bits(9, 6)})})});
        add_joz(specs);
        add_waitev(specs);
        // cfg #TARGET, rs1       (#TARGET is one prefixed keyword, unlike the "#" + number of a pin)
        specs.push_back({I_CFG,
            {kw(KW_CFG), group(GRP_CFG_TARGET, F_TARGET), comma(), reg(F_RS1)},
            join(header_funct3(OPCODE_RX, 7), {enc_rs1(), field_u(F_TARGET, {bits(8, 6)})})});

        return specs;
    }

}
