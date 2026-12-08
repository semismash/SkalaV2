#pragma once

#include <vector>

#include "../../core/target.hpp"

namespace mda_mod {

    // one id per encoding (isa.yaml lists 38, the assembler has more because @na and the optional operands are separate source forms)
    enum Inst : target_mod::InstructionID {
        // RR, written with a destination (WB = 1) and with @na (WB = 0)
        I_ADD = 1, I_ADD_NA, I_XOR, I_XOR_NA, I_SHL, I_SHL_NA, I_SHR, I_SHR_NA,
        I_CMP, I_CMP_NA, I_CMPA, I_CMPA_NA, I_AND, I_AND_NA, I_OR, I_OR_NA,
        // RI-A
        I_ADDI, I_ADDI_NA, I_XORI, I_XORI_NA, I_SHLI, I_SHLI_NA, I_SHRI, I_SHRI_NA,
        // RI-Z
        I_LB, I_LW, I_JRG,
        // SX
        I_SB, I_SW,
        // DI-L
        I_LUI, I_LBI,
        I_LLI_HEAD,         // hidden: first halfword of lli (rd + constant bits 23:16)
        I_LLI_SUFFIX,       // hidden: the raw halfword that follows (constant bits 15:0)
        I_LBI_WATCH,        // hidden: lbi whose 8-bit immediate is {mode[2:0], pin[4:0]}, the watcher arm word of $waitp
        // DI-Z
        I_JMP, I_PULL, I_RPIN, I_RPIN_PEND,
        // NX
        I_INP, I_OUTP, I_JNL,
        I_JOF, I_JOF_NOINV, I_JOF_INV,
        I_DL,
        I_FLG1, I_FLG2, I_FLG3, I_FLG4, I_FLG5, I_FLG6,     // flg with 1..6 keywords
        // RX
        I_JOC_ANY, I_JOC_NONE, I_JOC_ALL, I_JOC_NOTALL,
        I_PUSH, I_WPIN, I_DLRG,
        I_JOZ, I_JOZ_NOINV, I_JOZ_INV,
        I_WAITEV_FIRST,                         // 16 ids from here, see waitev_id()
        I_CFG = I_WAITEV_FIRST + 16
    };

    // waitev has 16 source forms: any/all, set/clear, with/without @consume, with/without the trailing delay
    constexpr target_mod::InstructionID waitev_id(bool all, bool clear, bool consume, bool has_delay) {
        return static_cast<target_mod::InstructionID>(
            I_WAITEV_FIRST + (all ? 8 : 0) + (clear ? 4 : 0) + (consume ? 2 : 0) + (has_delay ? 1 : 0));
    }

    std::vector<target_mod::InstructionSpec> mda_instruction_specs();

}
