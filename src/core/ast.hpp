#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>
#include <vector>

#include "types.hpp"
#include "directive.hpp"

namespace ast_mod {

    using NodeLoc = uint32_t;     // max ast size is 2^32 members

    struct RootNode { std::vector<NodeLoc> children; };
    struct SymbolNode { types_mod::TableID sym; };
    struct InstNode { types_mod::InstructionID inst; types_mod::MatchedFields fields; };
    struct PsInstNode { types_mod::PseudoInstID ps; types_mod::MatchedFields fields; };
    struct DirNode { types_mod::DirectiveID id; directive_mod::Directive dir; };
    struct MacroDefNode { types_mod::TableID macro; };            // stub, the body lives in the MacroTable
    struct MacroCallNode { types_mod::TableID macro; std::vector<NodeLoc> children; };  // filled by the expander

    using NodeType = std::variant<RootNode, SymbolNode, InstNode, PsInstNode, DirNode, MacroDefNode, MacroCallNode>;

    struct ASTNode {
        NodeType type;
        types_mod::FileLoc file_loc;
        std::optional<NodeLoc> origin;  // macro call that produced this node, empty for source nodes
    };

    class AST {
        std::vector<ASTNode> nodes;
    public:
        static constexpr NodeLoc ROOT = 0;
        AST();  // creates the root node at position 0
        NodeLoc add(NodeType type, types_mod::FileLoc file_loc, NodeLoc parent = ROOT); // append to specific node and return new nodeloc
        const ASTNode& get(NodeLoc loc) const;  // get node ref from specific nodeloc
        std::span<const NodeLoc> children(NodeLoc loc) const; // get range of nodelocs to child of AST.
        std::size_t size() const;
    };

}