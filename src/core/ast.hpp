#pragma once

#include <vector>
#include <cstdint>
#include <variant>

#include "types.hpp"

namespace ast_mod {

    struct RootNode {};
    struct SectionNode {};
    struct LabelNode {};
    struct InstNode {};
    struct PsInstNode {};
    struct MacroNode {};
    struct DirNode {};
    struct MarkerNode {};

    using NodeLoc = uint32_t;     // max ast size is 2^32 members
    using NodeType = std::variant<RootNode, SectionNode, LabelNode, InstNode, PsInstNode, MacroNode, DirNode, MarkerNode>;

    struct ASTNode {
        NodeType type;
        NodeLoc node_loc;
        types_mod::FileLoc file_loc;
    };

    class AST { std::vector<ASTNode> ast; };

}