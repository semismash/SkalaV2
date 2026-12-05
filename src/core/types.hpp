#pragma once

#include <cstddef>
#include <cstdint>

namespace types_mod {

    using Num = int64_t;

    struct FileLoc {    // file location for debugging
        std::size_t file_id;
        std::size_t line;
        std::size_t col;
    };

    enum class SecType {
        Text,
        Data,
        BSS,
        ROData,
    };

}