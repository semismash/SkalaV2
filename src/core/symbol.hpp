#pragma once

#include <cassert>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ast.hpp"
#include "types.hpp"

namespace symbol_mod {

    using TableID = types_mod::TableID;

    struct Variable { 
        std::string name;
        ast_mod::NodeLoc node_loc;
        types_mod::FileLoc file_loc;
        std::optional<types_mod::Num> value;
        std::optional<types_mod::MemIndex> mem_index; // which memory block it lives in
    };

    struct Macro { 
        std::string name;
        ast_mod::NodeLoc node_loc;  // macro stub node
        types_mod::FileLoc file_loc;
        std::vector<ast_mod::ASTNode> body;
    };

    template <typename T>
    class SymbolTable {
    protected:
        std::vector<T> table;
    public:
        std::expected<TableID, TableID> define(T entry) {
            TableID i = 0;
            for (; i < table.size(); i++) {
                const auto& e = table[i];
                if (entry.name == e.name) { return std::unexpected<TableID>(i); }
            }
            table.push_back(std::move(entry));
            return i;
        }
        std::optional<TableID> find(std::string_view name) const {
            for (TableID i = 0; i < table.size(); i++) {
                const auto& e = table[i];
                if (name == e.name) { return i; }
            }
            return std::nullopt;
        }
        const T& get(TableID id) const {
            assert(id < table.size());
            return table[id];
        }
        T& get(TableID id) {
            assert(id < table.size());
            return table[id];
        }
        std::size_t size() const { return table.size(); }
    };

    class VarTable : public SymbolTable<Variable> {
    public:
        void set_value(TableID id, types_mod::Num val);
        void set_mem_idx(TableID id, types_mod::MemIndex idx);
    };

    class MacroTable : public SymbolTable<Macro> { };   // nothing here

}