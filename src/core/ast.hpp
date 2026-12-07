#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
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
        AST() { nodes.push_back(ASTNode{RootNode{}, {}, std::nullopt}); }   // the root is always node 0

        NodeLoc add(ASTNode node);                  // appends, returns its position (assert it fits in 32 bits)
        NodeLoc add_top_level(ASTNode node);        // add() and also appends the position to the root's children
        ASTNode& get(NodeLoc loc);                  // assert(loc < nodes.size())
        const ASTNode& get(NodeLoc loc) const;
        const std::vector<NodeLoc>& top_level() const;   // the root's children, in source order
        std::size_t size() const;
    };

}