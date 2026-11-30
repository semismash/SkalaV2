#pragma once

#include <memory>
#include <vector>
#include <cstdint>

namespace ast {

    class ASTNode {
        std::vector<std::unique_ptr<ASTNode>> nodes;
    };

}