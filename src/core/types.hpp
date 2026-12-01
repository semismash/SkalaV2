#pragma once

#include <cstddef>

namespace types_mod {

    struct FileLoc {    // file location for debugging
        std::size_t file_id;
        std::size_t line;
        std::size_t col;
    }

    

}