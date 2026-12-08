#include "mda_pseudos.hpp"

#include <utility>

#include "mda_dsl.hpp"
#include "mda_instructions.hpp"
#include "mda_target.hpp"

namespace mda_mod {

    namespace {

        using namespace target_mod;
        using namespace dsl;
        using types_mod::Num;

        constexpr Num REG_RSP = 0;      // r0
        constexpr Num REG_RAD = 1;      // r1
        constexpr Num FLAG_Z = 0;
        constexpr Num FLAG_N = 1;
        constexpr Num CFG_TARGET_WATCH = 1;
        constexpr Num RPIN_MODE_EVENT_CLR = 2;
        constexpr uint32_t MASK_MSG_N_OR_MSG_P = (1u << 9) | (1u << 10);    // M_MSG_N | M_MSG_P
        constexpr uint32_t MASK_PE = 1u << 11;                              // M_PE

        TokenPattern reg(FieldID field) { return group(GRP_REGISTER, field); }

        // <---------- conditions ---------->
        Condition is_number(FieldID field) { return CondIsSymbol{field, false}; }
        Condition is_symbol(FieldID field) { return CondIsSymbol{field, true}; }
        Condition at_least(FieldID field, Num number) { return CondConst{Cmp::GE, field, number}; }
        Condition at_most(FieldID field, Num number) { return CondConst{Cmp::LE, field, number}; }
        Condition same_register(FieldID a, FieldID b) { return CondField{Cmp::EQ, a, b}; }
        Condition other_register(FieldID a, FieldID b) { return CondField{Cmp::NE, a, b}; }

        // <---------- lli: head halfword + raw suffix halfword ---------->

        // The 24 bit constant is bits 23:16 in the head's imm and bits 15:0 in the suffix. The slices work on a label too (its address is cut up).
        std::vector<InstEmit> lli_from_field(FieldAssignment rd, FieldID source, std::optional<uint8_t> label_here = std::nullopt) {
            return {
                emit(I_LLI_HEAD, {std::move(rd), copy_slice(F_IMM, source, 16, 8)}, label_here),
                emit(I_LLI_SUFFIX, {copy_slice(F_SUFFIX, source, 0, 16)})
            };
        }
        std::vector<InstEmit> lli_from_constant(FieldAssignment rd, uint32_t constant, std::optional<uint8_t> label_here = std::nullopt) {
            return {
                emit(I_LLI_HEAD, {std::move(rd), set(F_IMM, (constant >> 16) & 0xFF)}, label_here),
                emit(I_LLI_SUFFIX, {set(F_SUFFIX, constant & 0xFFFF)})
            };
        }

        // <---------- near / far jumps ---------->

        /*
            near:  prefix..., NEAR  label
            far:   prefix..., FAR   skip      (the inverted condition)
                              jnl   label
                       skip:
            Listed smallest first. The near jump takes its distance from a symbol, so layout steps to the far form only when it does not fit.
        */
        std::vector<PseudoExpansion> jump_expansions(
            const std::vector<InstEmit>& prefix, InstructionID near_id, InstructionID far_id, const std::vector<FieldAssignment>& shared)
        {
            std::vector<InstEmit> near_insts = prefix;
            std::vector<FieldAssignment> near_assignments = shared;
            near_assignments.push_back(copy(F_OFFSET, F_LABEL));
            near_insts.push_back(emit(near_id, std::move(near_assignments)));

            std::vector<InstEmit> far_insts = prefix;
            std::vector<FieldAssignment> far_assignments = shared;
            far_assignments.push_back(to_local(F_OFFSET, 0));
            far_insts.push_back(emit(far_id, std::move(far_assignments)));
            far_insts.push_back(emit(I_JNL, {copy(F_OFFSET, F_LABEL)}));

            return {expansion(std::move(near_insts)), expansion(std::move(far_insts), {}, {0})};
        }

        // <---------- spec builders ---------->

        PseudoInstSpec simple(PseudoInstID id, KeywordID mnemonic, std::vector<TokenPattern> operands, std::vector<PseudoExpansion> expansions) {
            std::vector<TokenPattern> tokens = {kw(mnemonic)};
            for (TokenPattern& operand : operands) { tokens.push_back(std::move(operand)); }
            return PseudoInstSpec{id, std::move(tokens), std::move(expansions)};
        }


        // pattern shorthands
        std::vector<TokenPattern> rd_rs1()      { return {reg(F_RD), comma(), reg(F_RS1)}; }
        std::vector<TokenPattern> rd_rs1_rs2()  { return {reg(F_RD), comma(), reg(F_RS1), comma(), reg(F_RS2)}; }

        // all the plain, fixed-size ones
        void add_basic(std::vector<PseudoInstSpec>& out) {
            // lli rd, imm24  (a real MDA mnemonic, the only "pseudo" without the $ because it always costs exactly 2 slots)
            out.push_back(simple(PS_LLI, KW_LLI, {reg(F_RD), comma(), value(F_IMM)}, {
                expansion(lli_from_field(copy(F_RD, F_RD), F_IMM), {is_symbol(F_IMM)}),
                expansion(lli_from_field(copy(F_RD, F_RD), F_IMM), {is_number(F_IMM), at_least(F_IMM, 0), at_most(F_IMM, 0xFFFFFF)})
            }));

            // $nop = jnl 0,  $halt = jnl -1
            out.push_back(simple(PS_NOP, KW_PS_NOP, {}, {expansion({emit(I_JNL, {set(F_OFFSET, 0)})})}));
            out.push_back(simple(PS_HALT, KW_PS_HALT, {}, {expansion({emit(I_JNL, {set(F_OFFSET, -1)})})}));

            // $mv rd, rs1 = addi rd, rs1, 0
            out.push_back(simple(PS_MV, KW_PS_MV, rd_rs1(), {
                expansion({emit(I_ADDI, {copy(F_RD, F_RD), copy(F_RS1, F_RS1), set(F_IMM, 0)})})
            }));
            // $not rd, rs1 = xori rd, rs1, -1
            out.push_back(simple(PS_NOT, KW_PS_NOT, rd_rs1(), {
                expansion({emit(I_XORI, {copy(F_RD, F_RD), copy(F_RS1, F_RS1), set(F_IMM, -1)})})
            }));
            // $neg rd, rs1 = xori rd, rs1, -1 ; addi rd, rd, 1
            out.push_back(simple(PS_NEG, KW_PS_NEG, rd_rs1(), {
                expansion({
                    emit(I_XORI, {copy(F_RD, F_RD), copy(F_RS1, F_RS1), set(F_IMM, -1)}),
                    emit(I_ADDI, {copy(F_RD, F_RD), copy(F_RS1, F_RD), set(F_IMM, 1)})
                })
            }));

            // $sub rd, rs1, rs2   (no scratch register, see Assembly.md)
            out.push_back(simple(PS_SUB, KW_PS_SUB, rd_rs1_rs2(), {
                // rd = rs1 = rs2: the result is 0
                expansion({emit(I_XOR, {copy(F_RD, F_RD), copy(F_RS1, F_RD), copy(F_RS2, F_RD)})},
                          {same_register(F_RD, F_RS1), same_register(F_RD, F_RS2)}),
                // rd != rs2:  rd = ~rs1 ; rd += rs2 ; rd = ~rd
                expansion({
                    emit(I_XORI, {copy(F_RD, F_RD), copy(F_RS1, F_RS1), set(F_IMM, -1)}),
                    emit(I_ADD,  {copy(F_RD, F_RD), copy(F_RS1, F_RD), copy(F_RS2, F_RS2)}),
                    emit(I_XORI, {copy(F_RD, F_RD), copy(F_RS1, F_RD), set(F_IMM, -1)})
                }, {other_register(F_RD, F_RS2)}),
                // rd == rs2:  rd = ~rd ; rd += rs1 ; rd += 1
                expansion({
                    emit(I_XORI, {copy(F_RD, F_RD), copy(F_RS1, F_RD), set(F_IMM, -1)}),
                    emit(I_ADD,  {copy(F_RD, F_RD), copy(F_RS1, F_RD), copy(F_RS2, F_RS1)}),
                    emit(I_ADDI, {copy(F_RD, F_RD), copy(F_RS1, F_RD), set(F_IMM, 1)})
                }, {same_register(F_RD, F_RS2)})
            }));

            // $li rd, imm   smallest form first. A label always takes lli so the size never depends on where the label ends up.
            out.push_back(simple(PS_LI, KW_PS_LI, {reg(F_RD), comma(), value(F_IMM)}, {
                expansion({emit(I_LBI, {copy(F_RD, F_RD), copy(F_IMM, F_IMM)})},
                          {is_number(F_IMM), at_least(F_IMM, 0), at_most(F_IMM, 255)}),
                expansion(lli_from_field(copy(F_RD, F_RD), F_IMM),
                          {is_number(F_IMM), at_least(F_IMM, 0), at_most(F_IMM, 0xFFFFFF)}),
                expansion(lli_from_field(copy(F_RD, F_RD), F_IMM), {is_symbol(F_IMM)}),
                // full 32 bit (this includes the negative constants): lli for bits 23:0, then lui for bits 31:24
                [&] {
                    std::vector<InstEmit> insts = lli_from_field(copy(F_RD, F_RD), F_IMM);
                    insts.push_back(emit(I_LUI, {copy(F_RD, F_RD), copy_slice(F_IMM, F_IMM, 24, 8)}));
                    return expansion(std::move(insts), {is_number(F_IMM), at_least(F_IMM, -2147483648LL), at_most(F_IMM, 4294967295LL)});
                }()
            }));

            // $ret = jrg rad, rad, 0
            out.push_back(simple(PS_RET, KW_PS_RET, {}, {
                expansion({emit(I_JRG, {set(F_RD, REG_RAD), set(F_RS1, REG_RAD), set(F_IMM, 0)})})
            }));

            // $spush rs = addi rsp, rsp, -4 ; sw rs, 0(rsp)          (the pattern calls the pushed register F_RS1)
            out.push_back(simple(PS_SPUSH, KW_PS_SPUSH, {reg(F_RS1)}, {
                expansion({
                    emit(I_ADDI, {set(F_RD, REG_RSP), set(F_RS1, REG_RSP), set(F_IMM, -4)}),
                    emit(I_SW,   {copy(F_RS2, F_RS1), set(F_RS1, REG_RSP), set(F_OFFSET, 0)})
                })
            }));
            // $spop rd = lw rd, 0(rsp) ; addi rsp, rsp, 4
            out.push_back(simple(PS_SPOP, KW_PS_SPOP, {reg(F_RD)}, {
                expansion({
                    emit(I_LW,   {copy(F_RD, F_RD), set(F_RS1, REG_RSP), set(F_OFFSET, 0)}),
                    emit(I_ADDI, {set(F_RD, REG_RSP), set(F_RS1, REG_RSP), set(F_IMM, 4)})
                })
            }));

            // $call label = jmp rad, label   or, too far:  lli rad, label ; jrg rad, rad, 0
            {
                std::vector<InstEmit> far_insts = lli_from_field(set(F_RD, REG_RAD), F_LABEL);
                far_insts.push_back(emit(I_JRG, {set(F_RD, REG_RAD), set(F_RS1, REG_RAD), set(F_IMM, 0)}));
                out.push_back(simple(PS_CALL, KW_PS_CALL, {value(F_LABEL)}, {
                    expansion({emit(I_JMP, {set(F_RD, REG_RAD), copy(F_OFFSET, F_LABEL)})}),
                    expansion(std::move(far_insts))
                }));
            }

            // $park rt = lli rt, M_MSG_N | M_MSG_P ; waitev rt, @any, @set, @consume ; jnl back to the waitev
            {
                std::vector<InstEmit> insts = lli_from_constant(copy(F_RD, F_RT), MASK_MSG_N_OR_MSG_P);
                insts.push_back(emit(waitev_id(false, false, true, false), {copy(F_RS1, F_RT)}, 0));
                insts.push_back(emit(I_JNL, {to_local(F_OFFSET, 0)}));
                out.push_back(simple(PS_PARK, KW_PS_PARK, {reg(F_RT)}, {expansion(std::move(insts))}));
            }

            // $waitp rt, #pin, @posedge|@negedge|@anyedge|@high|@low   (about 10 slots, see Assembly.md)
            {
                std::vector<InstEmit> insts;
                insts.push_back(emit(I_LBI_WATCH, {copy(F_RD, F_RT), copy(F_MODE, F_MODE), copy(F_PIN, F_PIN)}));    // arm: {mode, pin}
                insts.push_back(emit(I_CFG, {copy(F_RS1, F_RT), set(F_TARGET, CFG_TARGET_WATCH)}));
                append(insts, lli_from_constant(copy(F_RD, F_RT), MASK_PE, 0));                                      // wait:
                insts.push_back(emit(waitev_id(false, false, false, false), {copy(F_RS1, F_RT)}));
                insts.push_back(emit(I_RPIN, {copy(F_RD, F_RT), copy(F_PIN, F_PIN), set(F_MODE, RPIN_MODE_EVENT_CLR)}));
                insts.push_back(emit(I_ADDI_NA, {copy(F_RS1, F_RT), set(F_IMM, 0)}));
                insts.push_back(emit(I_JOF, {set(F_FLAG, FLAG_Z), to_local(F_OFFSET, 0)}));
                insts.push_back(emit(I_LBI, {copy(F_RD, F_RT), copy(F_IMM, F_PIN)}));                                // disarm: {OFF = 0, pin}
                insts.push_back(emit(I_CFG, {copy(F_RS1, F_RT), set(F_TARGET, CFG_TARGET_WATCH)}));
                out.push_back(simple(PS_WAITP, KW_PS_WAITP,
                    {reg(F_RT), comma(), punct("#"), value(F_PIN), comma(), group(GRP_WATCH_MODE, F_MODE)},
                    {expansion(std::move(insts))}));
            }
        }

        // $jof / $joc / $joz, each with an explicit mode or without one (= the non-inverted form)
        void add_conditional_jumps(std::vector<PseudoInstSpec>& out) {
            const std::vector<FieldAssignment> flag_assignment = {copy(F_FLAG, F_FLAG)};
            const std::vector<FieldAssignment> register_assignment = {copy(F_RS1, F_RS1)};

            const std::vector<TokenPattern> flag_head = {group(GRP_FLAG, F_FLAG), comma()};
            auto with_mode = [](std::vector<TokenPattern> head, std::optional<KeywordID> mode) {
                if (mode) { head.push_back(kw(*mode)); head.push_back(comma()); }
                head.push_back(value(F_LABEL));
                return head;
            };

            out.push_back(simple(PS_JOF_DEFAULT, KW_PS_JOF, with_mode(flag_head, std::nullopt), jump_expansions({}, I_JOF, I_JOF_INV, flag_assignment)));
            out.push_back(simple(PS_JOF_NOINV, KW_PS_JOF, with_mode(flag_head, KW_MOD_NOINV), jump_expansions({}, I_JOF, I_JOF_INV, flag_assignment)));
            out.push_back(simple(PS_JOF_INV, KW_PS_JOF, with_mode(flag_head, KW_MOD_INV), jump_expansions({}, I_JOF_INV, I_JOF, flag_assignment)));

            // the far form of joc swaps the mode: any <-> none, all <-> notall
            const std::vector<TokenPattern> register_head = {reg(F_RS1), comma()};
            out.push_back(simple(PS_JOC_ANY, KW_PS_JOC, with_mode(register_head, KW_MOD_ANY), jump_expansions({}, I_JOC_ANY, I_JOC_NONE, register_assignment)));
            out.push_back(simple(PS_JOC_NONE, KW_PS_JOC, with_mode(register_head, KW_MOD_NONE), jump_expansions({}, I_JOC_NONE, I_JOC_ANY, register_assignment)));
            out.push_back(simple(PS_JOC_ALL, KW_PS_JOC, with_mode(register_head, KW_MOD_ALL), jump_expansions({}, I_JOC_ALL, I_JOC_NOTALL, register_assignment)));
            out.push_back(simple(PS_JOC_NOTALL, KW_PS_JOC, with_mode(register_head, KW_MOD_NOTALL), jump_expansions({}, I_JOC_NOTALL, I_JOC_ALL, register_assignment)));

            out.push_back(simple(PS_JOZ_DEFAULT, KW_PS_JOZ, with_mode(register_head, std::nullopt), jump_expansions({}, I_JOZ, I_JOZ_INV, register_assignment)));
            out.push_back(simple(PS_JOZ_NOINV, KW_PS_JOZ, with_mode(register_head, KW_MOD_NOINV), jump_expansions({}, I_JOZ, I_JOZ_INV, register_assignment)));
            out.push_back(simple(PS_JOZ_INV, KW_PS_JOZ, with_mode(register_head, KW_MOD_INV), jump_expansions({}, I_JOZ_INV, I_JOZ, register_assignment)));
        }

        // $beq .. $ble: compare, then jump on Z or N. Greater-than and less-or-equal swap the operands instead of needing another flag.
        void add_compare_and_branch(std::vector<PseudoInstSpec>& out) {
            struct Branch { PseudoInstID id; KeywordID mnemonic; bool is_signed; bool swapped; Num flag; bool jump_if_clear; };
            const Branch branches[] = {
                {PS_BEQ,  KW_PS_BEQ,  false, false, FLAG_Z, false},
                {PS_BNE,  KW_PS_BNE,  false, false, FLAG_Z, true},
                {PS_BLTU, KW_PS_BLTU, false, false, FLAG_N, false},
                {PS_BGEU, KW_PS_BGEU, false, false, FLAG_N, true},
                {PS_BGTU, KW_PS_BGTU, false, true,  FLAG_N, false},
                {PS_BLEU, KW_PS_BLEU, false, true,  FLAG_N, true},
                {PS_BLT,  KW_PS_BLT,  true,  false, FLAG_N, false},
                {PS_BGE,  KW_PS_BGE,  true,  false, FLAG_N, true},
                {PS_BGT,  KW_PS_BGT,  true,  true,  FLAG_N, false},
                {PS_BLE,  KW_PS_BLE,  true,  true,  FLAG_N, true},
            };
            for (const Branch& branch : branches) {
                const FieldID first = branch.swapped ? F_RS2 : F_RS1;
                const FieldID second = branch.swapped ? F_RS1 : F_RS2;
                const std::vector<InstEmit> compare = {
                    emit(branch.is_signed ? I_CMPA_NA : I_CMP_NA, {copy(F_RS1, first), copy(F_RS2, second)})
                };
                const InstructionID near_id = branch.jump_if_clear ? I_JOF_INV : I_JOF;
                const InstructionID far_id = branch.jump_if_clear ? I_JOF : I_JOF_INV;
                out.push_back(simple(branch.id, branch.mnemonic, {reg(F_RS1), comma(), reg(F_RS2), comma(), value(F_LABEL)},
                    jump_expansions(compare, near_id, far_id, {set(F_FLAG, branch.flag)})));
            }

            // $beqz / $bnez = $joz, no compare and no flag touched
            out.push_back(simple(PS_BEQZ, KW_PS_BEQZ, {reg(F_RS1), comma(), value(F_LABEL)}, jump_expansions({}, I_JOZ, I_JOZ_INV, {copy(F_RS1, F_RS1)})));
            out.push_back(simple(PS_BNEZ, KW_PS_BNEZ, {reg(F_RS1), comma(), value(F_LABEL)}, jump_expansions({}, I_JOZ_INV, I_JOZ, {copy(F_RS1, F_RS1)})));
        }

    }

    std::vector<PseudoInstSpec> mda_pseudo_specs() {
        std::vector<PseudoInstSpec> specs;
        add_basic(specs);
        add_conditional_jumps(specs);
        add_compare_and_branch(specs);
        return specs;
    }

}
