#pragma once

#include "../../core/target.hpp"

namespace mda_mod {

    /*
        The MDA target as plain data. All ids stay below 0xF000, the ids from there up belong to default_directives_mod.
        Field names follow isa.yaml so the two files can be read side by side.
    */

    // <---------- KEYWORD GROUPS ---------->
    enum KwGroup : target_mod::KwGroupID {
        GRP_NONE = 0,
        GRP_MNEMONIC,           // add, xor, ...
        GRP_PSEUDO,             // $mv, $li, ... (prefix "$")
        GRP_REGISTER,           // r0-r7 and the ABI names, value = register number
        GRP_FLAG,               // Z, N, C, ... value = flag index
        GRP_RPIN_LEVEL_MODE,    // @level @event @event_clr, value = mode field
        GRP_RPIN_PEND_MODE,     // @pend @pend_clr, value = mode field
        GRP_CFG_TARGET,         // #PIN #WATCH ..., value = target field
        GRP_WATCH_MODE,         // @posedge ... (only $waitp), value = watcher code
        GRP_FLG_ACK,            // @ack_err ... @ring_prev, value = mask of the bit inside the flg field (bits 11:6)
        GRP_MODIFIER,           // @na @inv @any ... matched one by one, never by group
        GRP_DIRECTIVE
    };

    // <---------- KEYWORDS ---------->
    enum Kw : target_mod::KeywordID {
        // instruction mnemonics
        KW_ADD = 1, KW_XOR, KW_AND, KW_OR, KW_CMP, KW_CMPA, KW_SHL, KW_SHR,
        KW_ADDI, KW_XORI, KW_SHLI, KW_SHRI,
        KW_LBI, KW_LLI, KW_LUI,
        KW_JMP, KW_JRG, KW_JNL, KW_JOF, KW_JOC, KW_JOZ,
        KW_LB, KW_LW, KW_SB, KW_SW,
        KW_PULL, KW_PUSH, KW_INP, KW_OUTP, KW_RPIN, KW_WPIN,
        KW_DL, KW_DLRG, KW_WAITEV, KW_CFG, KW_FLG,

        // pseudo-instruction mnemonics ($ prefix)
        KW_PS_NOP, KW_PS_MV, KW_PS_NOT, KW_PS_NEG, KW_PS_SUB, KW_PS_LI,
        KW_PS_JOF, KW_PS_JOC, KW_PS_JOZ, KW_PS_CALL, KW_PS_RET,
        KW_PS_SPUSH, KW_PS_SPOP, KW_PS_HALT, KW_PS_PARK, KW_PS_WAITP,
        KW_PS_BEQ, KW_PS_BNE, KW_PS_BLTU, KW_PS_BGEU, KW_PS_BGTU, KW_PS_BLEU,
        KW_PS_BLT, KW_PS_BGE, KW_PS_BGT, KW_PS_BLE, KW_PS_BEQZ, KW_PS_BNEZ,

        // registers and their ABI aliases
        KW_R0, KW_R1, KW_R2, KW_R3, KW_R4, KW_R5, KW_R6, KW_R7,
        KW_RSP, KW_RAD, KW_RA0, KW_RA1, KW_RT0, KW_RT1, KW_RS0, KW_RS1,

        // flags
        KW_FLAG_Z, KW_FLAG_N, KW_FLAG_C, KW_FLAG_ERR, KW_FLAG_ERRC0, KW_FLAG_ERRC1, KW_FLAG_ERRC2,
        KW_FLAG_ISR_RDY, KW_FLAG_OSR_EMPTY, KW_FLAG_MSG_N, KW_FLAG_MSG_P, KW_FLAG_PE, KW_FLAG_OVR, KW_FLAG_TMR,

        // @modifiers
        KW_MOD_NA, KW_MOD_INV, KW_MOD_NOINV,
        KW_MOD_ALL, KW_MOD_ANY, KW_MOD_NONE, KW_MOD_NOTALL,
        KW_MOD_SET, KW_MOD_CLEAR, KW_MOD_CONSUME,
        KW_MOD_LEVEL, KW_MOD_EVENT, KW_MOD_EVENT_CLR, KW_MOD_PEND, KW_MOD_PEND_CLR,
        KW_MOD_ACK_ERR, KW_MOD_ACK_OVR, KW_MOD_ACK_MSGN, KW_MOD_ACK_MSGP, KW_MOD_RING_NEXT, KW_MOD_RING_PREV,
        KW_MOD_POSEDGE, KW_MOD_NEGEDGE, KW_MOD_ANYEDGE, KW_MOD_HIGH, KW_MOD_LOW,

        // #cfg targets
        KW_CFG_PIN, KW_CFG_WATCH, KW_CFG_ENG_DIV, KW_CFG_ENG_CTL, KW_CFG_ENG_ABORT, KW_CFG_TMR,

        // MDA directives
        KW_MDA, KW_ENTRY0, KW_ENTRY1, KW_ENTRY2
    };

    // <---------- FIELDS ---------->
    enum Field : target_mod::FieldID {
        F_RD = 1, F_RS1, F_RS2,
        F_IMM,          // immediate (addi, lbi, dl, jrg ...)
        F_OFFSET,       // memory offset, or the pc-relative distance of a jump instruction
        F_SHIFT, F_COUNT, F_PIN, F_MODE, F_FLAG, F_TARGET, F_DELAY,
        F_ACK_0, F_ACK_1, F_ACK_2, F_ACK_3, F_ACK_4, F_ACK_5,   // flg operands, all encode into bits 11:6 (see mda_instructions.cpp)
        F_SUFFIX,       // the raw halfword after lli
        F_LABEL,        // the jump target a pseudo-instruction was written with
        F_RT            // scratch register operand of $park and $waitp
    };

    // <---------- PSEUDO-INSTRUCTIONS ---------->
    enum PseudoInst : target_mod::PseudoInstID {
        PS_LLI = 1,
        PS_NOP, PS_MV, PS_NOT, PS_NEG, PS_SUB, PS_LI,
        PS_JOF_DEFAULT, PS_JOF_NOINV, PS_JOF_INV,
        PS_JOC_ANY, PS_JOC_ALL, PS_JOC_NONE, PS_JOC_NOTALL,
        PS_JOZ_DEFAULT, PS_JOZ_NOINV, PS_JOZ_INV,
        PS_CALL, PS_RET, PS_SPUSH, PS_SPOP, PS_HALT, PS_PARK, PS_WAITP,
        PS_BEQ, PS_BNE, PS_BLTU, PS_BGEU, PS_BGTU, PS_BLEU,
        PS_BLT, PS_BGE, PS_BGT, PS_BLE, PS_BEQZ, PS_BNEZ
    };

    // <---------- DIRECTIVES ---------->
    enum MdaDirective : target_mod::DirectiveID {
        DIR_MDA = 1, DIR_ENTRY0, DIR_ENTRY1, DIR_ENTRY2
    };

    target_mod::Target mda_target();

}
