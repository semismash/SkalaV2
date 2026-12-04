#pragma once

#include <cstddef>
#include <vector>

#include "ast.hpp"

namespace symbol_table_mod {

    using TableID = std::size_t;

    struct Label { TableID id; ast_mod::NodeLoc node_loc; };
    struct Macro { TableID id; ast_mod::NodeLoc node_loc; /* instruction types */ };

    class LabelTable {
        std::vector<Label> label_tabel;
    };

}