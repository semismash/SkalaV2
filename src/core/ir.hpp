#pragma once

#include "types.hpp"
#include "ast.hpp"

#include <cstdint>
#include <utility>
#include <vector>

namespace ir_mod {

    struct IRInstruction {
        types_mod::InstructionID inst;  // instruction ID for matching to target
        std::vector<std::pair<types_mod::FieldID, types_mod::Num>> fields;  // list of fields and respective values for encoding
    };
    struct IRData {
        uint8_t width_bytes;
        types_mod::Num value;   // bytes value (must be less than width)
    };
    struct IRBytes {    // regular data bytes
        std::vector<uint8_t> bytes;
    };
    struct IRReserved {
        uint64_t units;
    };

    using IRItemType = std::variant<IRInstruction, IRData, IRBytes, IRReserved>;

    struct IRItem { // single Item in IR, with respective address, variant, and locations
        uint64_t addr;              // address within its memory block
        IRItemType content;         // content of the IR (check variant above)
        types_mod::FileLoc loc;     // source location, for the listing and error messages
        ast_mod::NodeLoc origin;    // the AST node/pseudoinst it came from
    };

    struct IRBlock { types_mod::MemIndex mem; std::vector<IRItem> items; };   // one per memory block, in address order
    struct IR { std::vector<IRBlock> blocks; };

}