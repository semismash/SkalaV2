#pragma once

#include <vector>

#include "core/target.hpp"

namespace mda_mod {

    // The 35 mnemonics as 37 encodings (jof and joc each have two), in the order of isa.yaml.
    std::vector<target_mod::InstrDesc> mda_instruction_table();

}   // namespace mda_mod