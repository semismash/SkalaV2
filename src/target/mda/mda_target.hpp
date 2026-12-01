#pragma once

#include "core/target.hpp"

namespace mda_mod {

    // The MDA target. Built once, on the first call. This is the only thing outside target/mda/ that names MDA.
    const target_mod::Target& mda_target();

}   // namespace mda_mod