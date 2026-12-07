#include "ast.hpp"
#include "types.hpp"
#include "../utils/overload.hpp"
#include "../utils/panic.hpp"

#include <cassert>
#include <optional>
#include <span>
#include <variant>

namespace ast_mod {

    AST::AST() : nodes{} {  // creates the root node at position 0
        nodes.emplace_back(RootNode {}, types_mod::FileLoc{}, std::nullopt);
    }

    NodeLoc AST::add(NodeType type, types_mod::FileLoc file_loc, NodeLoc parent) {
        if (parent >= nodes.size()) { 
            panic::panic("ASSEMBLER ERROR: AST::add called with a parent that does not exist"); 
        }
        if (!std::holds_alternative<RootNode>(nodes[parent].type) 
            && !std::holds_alternative<MacroCallNode>(nodes[parent].type)) {
            panic::panic("ASSEMBLER ERROR: AST::add tried to add a child to a node that cannot have children");
        }
        NodeLoc new_loc = static_cast<NodeLoc>(nodes.size());
        nodes.push_back(ASTNode{std::move(type), file_loc, parent});
        std::visit(overload{
            [new_loc](RootNode& p) { p.children.push_back(new_loc); },
            [new_loc](MacroCallNode& p) { p.children.push_back(new_loc); },
            [](auto&) {}
        }, nodes[parent].type);
        return new_loc;
    }

    const ASTNode& AST::get(NodeLoc loc) const {
        assert(loc < nodes.size());
        return std::move(nodes[loc]);
    }

    std::span<const NodeLoc> AST::children(NodeLoc loc) const {
        assert(loc < nodes.size());
        return std::visit(overload{
            [](const RootNode& p) -> std::span<const NodeLoc> { return p.children; },
            [](const MacroCallNode& p) -> std::span<const NodeLoc> { return p.children; },
            [](const auto&) -> std::span<const NodeLoc> { return {}; }
        }, nodes[loc].type);
    }

    std::size_t AST::size() const {
        return nodes.size();
    }
    
}