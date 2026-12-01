#include "panic.hpp"
#include <cstdlib>
#include <print>
#include <source_location>
#include <string_view>

void panic::panic(std::string_view message, std::source_location loc) {
    std::println(stderr, 
        "An unexpected error has occurred in the program, due to a bug causing unintended control flow. Please check your code."
    );
    std::println(stderr, " {} ({}:{})", message, loc.file_name(), loc.line());
    std::abort();
}
