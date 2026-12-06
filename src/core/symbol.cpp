#include "symbol.hpp"

namespace symbol_mod {

    void VarTable::set_value(TableID id, types_mod::Num val) {
        auto& v = get(id);
        v.value = val;
    }

    void VarTable::set_mem_idx(TableID id, types_mod::MemIndex idx) {
        auto& v = get(id);
        v.mem_index = idx;
    }

};