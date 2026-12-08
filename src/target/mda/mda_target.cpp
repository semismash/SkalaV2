#include "mda_target.hpp"

#include "../../core/default_directives.hpp"
#include "mda_dsl.hpp"
#include "mda_instructions.hpp"
#include "mda_pseudos.hpp"

namespace mda_mod {

    namespace {

        using namespace target_mod;
        using namespace dsl;

        // <---------- keywords ---------->

        KeywordSpec bare(KeywordID id, std::string_view name, uint32_t value, KwGroupID group) {
            return KeywordSpec{id, std::nullopt, name, value, group};
        }
        KeywordSpec prefixed(KeywordID id, std::string_view prefix, std::string_view name, uint32_t value, KwGroupID group) {
            return KeywordSpec{id, prefix, name, value, group};
        }

        std::vector<KeywordSpec> mda_keywords() {
            return {
                // instruction mnemonics
                bare(KW_ADD, "add", 0, GRP_MNEMONIC),     bare(KW_XOR, "xor", 0, GRP_MNEMONIC),
                bare(KW_AND, "and", 0, GRP_MNEMONIC),     bare(KW_OR, "or", 0, GRP_MNEMONIC),
                bare(KW_CMP, "cmp", 0, GRP_MNEMONIC),     bare(KW_CMPA, "cmpa", 0, GRP_MNEMONIC),
                bare(KW_SHL, "shl", 0, GRP_MNEMONIC),     bare(KW_SHR, "shr", 0, GRP_MNEMONIC),
                bare(KW_ADDI, "addi", 0, GRP_MNEMONIC),   bare(KW_XORI, "xori", 0, GRP_MNEMONIC),
                bare(KW_SHLI, "shli", 0, GRP_MNEMONIC),   bare(KW_SHRI, "shri", 0, GRP_MNEMONIC),
                bare(KW_LBI, "lbi", 0, GRP_MNEMONIC),     bare(KW_LLI, "lli", 0, GRP_MNEMONIC),
                bare(KW_LUI, "lui", 0, GRP_MNEMONIC),
                bare(KW_JMP, "jmp", 0, GRP_MNEMONIC),     bare(KW_JRG, "jrg", 0, GRP_MNEMONIC),
                bare(KW_JNL, "jnl", 0, GRP_MNEMONIC),     bare(KW_JOF, "jof", 0, GRP_MNEMONIC),
                bare(KW_JOC, "joc", 0, GRP_MNEMONIC),     bare(KW_JOZ, "joz", 0, GRP_MNEMONIC),
                bare(KW_LB, "lb", 0, GRP_MNEMONIC),       bare(KW_LW, "lw", 0, GRP_MNEMONIC),
                bare(KW_SB, "sb", 0, GRP_MNEMONIC),       bare(KW_SW, "sw", 0, GRP_MNEMONIC),
                bare(KW_PULL, "pull", 0, GRP_MNEMONIC),   bare(KW_PUSH, "push", 0, GRP_MNEMONIC),
                bare(KW_INP, "inp", 0, GRP_MNEMONIC),     bare(KW_OUTP, "outp", 0, GRP_MNEMONIC),
                bare(KW_RPIN, "rpin", 0, GRP_MNEMONIC),   bare(KW_WPIN, "wpin", 0, GRP_MNEMONIC),
                bare(KW_DL, "dl", 0, GRP_MNEMONIC),       bare(KW_DLRG, "dlrg", 0, GRP_MNEMONIC),
                bare(KW_WAITEV, "waitev", 0, GRP_MNEMONIC),
                bare(KW_CFG, "cfg", 0, GRP_MNEMONIC),     bare(KW_FLG, "flg", 0, GRP_MNEMONIC),

                // pseudo-instruction mnemonics
                prefixed(KW_PS_NOP, "$", "nop", 0, GRP_PSEUDO),     prefixed(KW_PS_MV, "$", "mv", 0, GRP_PSEUDO),
                prefixed(KW_PS_NOT, "$", "not", 0, GRP_PSEUDO),     prefixed(KW_PS_NEG, "$", "neg", 0, GRP_PSEUDO),
                prefixed(KW_PS_SUB, "$", "sub", 0, GRP_PSEUDO),     prefixed(KW_PS_LI, "$", "li", 0, GRP_PSEUDO),
                prefixed(KW_PS_JOF, "$", "jof", 0, GRP_PSEUDO),     prefixed(KW_PS_JOC, "$", "joc", 0, GRP_PSEUDO),
                prefixed(KW_PS_JOZ, "$", "joz", 0, GRP_PSEUDO),     prefixed(KW_PS_CALL, "$", "call", 0, GRP_PSEUDO),
                prefixed(KW_PS_RET, "$", "ret", 0, GRP_PSEUDO),     prefixed(KW_PS_SPUSH, "$", "spush", 0, GRP_PSEUDO),
                prefixed(KW_PS_SPOP, "$", "spop", 0, GRP_PSEUDO),   prefixed(KW_PS_HALT, "$", "halt", 0, GRP_PSEUDO),
                prefixed(KW_PS_PARK, "$", "park", 0, GRP_PSEUDO),   prefixed(KW_PS_WAITP, "$", "waitp", 0, GRP_PSEUDO),
                prefixed(KW_PS_BEQ, "$", "beq", 0, GRP_PSEUDO),     prefixed(KW_PS_BNE, "$", "bne", 0, GRP_PSEUDO),
                prefixed(KW_PS_BLTU, "$", "bltu", 0, GRP_PSEUDO),   prefixed(KW_PS_BGEU, "$", "bgeu", 0, GRP_PSEUDO),
                prefixed(KW_PS_BGTU, "$", "bgtu", 0, GRP_PSEUDO),   prefixed(KW_PS_BLEU, "$", "bleu", 0, GRP_PSEUDO),
                prefixed(KW_PS_BLT, "$", "blt", 0, GRP_PSEUDO),     prefixed(KW_PS_BGE, "$", "bge", 0, GRP_PSEUDO),
                prefixed(KW_PS_BGT, "$", "bgt", 0, GRP_PSEUDO),     prefixed(KW_PS_BLE, "$", "ble", 0, GRP_PSEUDO),
                prefixed(KW_PS_BEQZ, "$", "beqz", 0, GRP_PSEUDO),   prefixed(KW_PS_BNEZ, "$", "bnez", 0, GRP_PSEUDO),

                // registers, value = register number. The ABI names are aliases of r0-r7 in that order.
                bare(KW_R0, "r0", 0, GRP_REGISTER), bare(KW_R1, "r1", 1, GRP_REGISTER),
                bare(KW_R2, "r2", 2, GRP_REGISTER), bare(KW_R3, "r3", 3, GRP_REGISTER),
                bare(KW_R4, "r4", 4, GRP_REGISTER), bare(KW_R5, "r5", 5, GRP_REGISTER),
                bare(KW_R6, "r6", 6, GRP_REGISTER), bare(KW_R7, "r7", 7, GRP_REGISTER),
                bare(KW_RSP, "rsp", 0, GRP_REGISTER), bare(KW_RAD, "rad", 1, GRP_REGISTER),
                bare(KW_RA0, "ra0", 2, GRP_REGISTER), bare(KW_RA1, "ra1", 3, GRP_REGISTER),
                bare(KW_RT0, "rt0", 4, GRP_REGISTER), bare(KW_RT1, "rt1", 5, GRP_REGISTER),
                bare(KW_RS0, "rs0", 6, GRP_REGISTER), bare(KW_RS1, "rs1", 7, GRP_REGISTER),

                // flags, value = flag index (14 and 15 are spare and have no name)
                bare(KW_FLAG_Z, "Z", 0, GRP_FLAG),               bare(KW_FLAG_N, "N", 1, GRP_FLAG),
                bare(KW_FLAG_C, "C", 2, GRP_FLAG),               bare(KW_FLAG_ERR, "ERR", 3, GRP_FLAG),
                bare(KW_FLAG_ERRC0, "ERRC0", 4, GRP_FLAG),       bare(KW_FLAG_ERRC1, "ERRC1", 5, GRP_FLAG),
                bare(KW_FLAG_ERRC2, "ERRC2", 6, GRP_FLAG),       bare(KW_FLAG_ISR_RDY, "ISR_RDY", 7, GRP_FLAG),
                bare(KW_FLAG_OSR_EMPTY, "OSR_EMPTY", 8, GRP_FLAG), bare(KW_FLAG_MSG_N, "MSG_N", 9, GRP_FLAG),
                bare(KW_FLAG_MSG_P, "MSG_P", 10, GRP_FLAG),      bare(KW_FLAG_PE, "PE", 11, GRP_FLAG),
                bare(KW_FLAG_OVR, "OVR", 12, GRP_FLAG),          bare(KW_FLAG_TMR, "TMR", 13, GRP_FLAG),

                // @modifiers that are matched one by one (the value is unused)
                prefixed(KW_MOD_NA, "@", "na", 0, GRP_MODIFIER),         prefixed(KW_MOD_INV, "@", "inv", 0, GRP_MODIFIER),
                prefixed(KW_MOD_NOINV, "@", "noinv", 0, GRP_MODIFIER),   prefixed(KW_MOD_ALL, "@", "all", 0, GRP_MODIFIER),
                prefixed(KW_MOD_ANY, "@", "any", 0, GRP_MODIFIER),       prefixed(KW_MOD_NONE, "@", "none", 0, GRP_MODIFIER),
                prefixed(KW_MOD_NOTALL, "@", "notall", 0, GRP_MODIFIER), prefixed(KW_MOD_SET, "@", "set", 0, GRP_MODIFIER),
                prefixed(KW_MOD_CLEAR, "@", "clear", 0, GRP_MODIFIER),   prefixed(KW_MOD_CONSUME, "@", "consume", 0, GRP_MODIFIER),

                // rpin modes, value = the mode field
                prefixed(KW_MOD_LEVEL, "@", "level", 0, GRP_RPIN_LEVEL_MODE),
                prefixed(KW_MOD_EVENT, "@", "event", 1, GRP_RPIN_LEVEL_MODE),
                prefixed(KW_MOD_EVENT_CLR, "@", "event_clr", 2, GRP_RPIN_LEVEL_MODE),
                prefixed(KW_MOD_PEND, "@", "pend", 3, GRP_RPIN_PEND_MODE),
                prefixed(KW_MOD_PEND_CLR, "@", "pend_clr", 4, GRP_RPIN_PEND_MODE),

                // flg keywords, value = the bit inside flg's 6 bit field (word bits 11:6)
                prefixed(KW_MOD_ACK_ERR, "@", "ack_err", 1, GRP_FLG_ACK),   prefixed(KW_MOD_ACK_OVR, "@", "ack_ovr", 2, GRP_FLG_ACK),
                prefixed(KW_MOD_ACK_MSGN, "@", "ack_msgn", 4, GRP_FLG_ACK), prefixed(KW_MOD_ACK_MSGP, "@", "ack_msgp", 8, GRP_FLG_ACK),
                prefixed(KW_MOD_RING_NEXT, "@", "ring_next", 16, GRP_FLG_ACK), prefixed(KW_MOD_RING_PREV, "@", "ring_prev", 32, GRP_FLG_ACK),

                // $waitp modes, value = the watcher code (W_LOW = 1, W_HIGH = 2, W_POS = 5, W_NEG = 6, W_ANY = 7)
                prefixed(KW_MOD_POSEDGE, "@", "posedge", 5, GRP_WATCH_MODE), prefixed(KW_MOD_NEGEDGE, "@", "negedge", 6, GRP_WATCH_MODE),
                prefixed(KW_MOD_ANYEDGE, "@", "anyedge", 7, GRP_WATCH_MODE), prefixed(KW_MOD_HIGH, "@", "high", 2, GRP_WATCH_MODE),
                prefixed(KW_MOD_LOW, "@", "low", 1, GRP_WATCH_MODE),

                // cfg targets (#NAME, one prefixed keyword; a pin "#17" is "#" followed by a number instead)
                prefixed(KW_CFG_PIN, "#", "PIN", 0, GRP_CFG_TARGET),         prefixed(KW_CFG_WATCH, "#", "WATCH", 1, GRP_CFG_TARGET),
                prefixed(KW_CFG_ENG_DIV, "#", "ENG_DIV", 2, GRP_CFG_TARGET), prefixed(KW_CFG_ENG_CTL, "#", "ENG_CTL", 3, GRP_CFG_TARGET),
                prefixed(KW_CFG_ENG_ABORT, "#", "ENG_ABORT", 4, GRP_CFG_TARGET), prefixed(KW_CFG_TMR, "#", "TMR", 5, GRP_CFG_TARGET),

                // MDA directives
                prefixed(KW_MDA, ".", "mda", 0, GRP_DIRECTIVE),
                prefixed(KW_ENTRY0, ".", "entry0", 0, GRP_DIRECTIVE),
                prefixed(KW_ENTRY1, ".", "entry1", 1, GRP_DIRECTIVE),
                prefixed(KW_ENTRY2, ".", "entry2", 2, GRP_DIRECTIVE),
            };
        }

        // <---------- directives ---------->

        // .mda marks the file, .entryN marks the current .text address as the start PC of thread N (known only after layout, so backend)
        std::vector<DirectiveSpec> mda_directive_specs() {
            using namespace directive_mod;
            return {
                DirectiveSpec{DIR_MDA, {kw(KW_MDA)}, Directive{DirMDAMagic{}}, DirPhase::Frontend, {}},
                DirectiveSpec{DIR_ENTRY0, {kw(KW_ENTRY0)}, Directive{DirEntryN{0}}, DirPhase::Backend, {types_mod::SecType::Text}},
                DirectiveSpec{DIR_ENTRY1, {kw(KW_ENTRY1)}, Directive{DirEntryN{1}}, DirPhase::Backend, {types_mod::SecType::Text}},
                DirectiveSpec{DIR_ENTRY2, {kw(KW_ENTRY2)}, Directive{DirEntryN{2}}, DirPhase::Backend, {types_mod::SecType::Text}},
            };
        }

        // <---------- memory ---------->

        MemLayout mda_mem_layout() {
            constexpr types_mod::MemIndex IMEM = 0;
            constexpr types_mod::MemIndex DMEM = 1;
            return MemLayout{
                16,     // every instruction slot is one 16 bit halfword
                {
                    // IMEM: 1024 halfwords, one address = one halfword, so lli (2 slots) advances the address by 2
                    MemBlock{"IMEM", 16, 1024, true, 1, ByteOrder::LittleEndian},
                    // DMEM: 1024 bytes, byte addressed, written by the loader in whole words
                    MemBlock{"DMEM", 8, 1024, false, 4, ByteOrder::LittleEndian},
                },
                {
                    SectionBinding{types_mod::SecType::Text, IMEM},
                    SectionBinding{types_mod::SecType::Data, DMEM},
                    SectionBinding{types_mod::SecType::BSS, DMEM},
                    SectionBinding{types_mod::SecType::ROData, DMEM},
                }
            };
        }

    }

    Target mda_target() {
        Target target;
        target.target_name = "MDA";
        target.kw_list = mda_keywords();
        default_directives_mod::add_default_directives(target);     // before our own directives, as default_directives.hpp asks

        target.inst_list = mda_instruction_specs();
        target.ps_list = mda_pseudo_specs();

        for (DirectiveSpec& spec : mda_directive_specs()) { target.dir_list.push_back(std::move(spec)); }

        target.program_rules = ProgramRules{DIR_MDA, {DIR_ENTRY0, DIR_ENTRY1, DIR_ENTRY2}};
        target.mem_layout = mda_mem_layout();
        return target;
    }

}
