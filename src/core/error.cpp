#include "error.hpp"
#include <cstdio>
#include <print>

namespace error_mod {

    Error::Error(AssemblerError err_type, types_mod::FileLoc file_loc) :
    err_type(err_type) , file_loc(file_loc) { }

    std::string Error::fmt_err(std::ifstream& src, uint8_t max_fwd_ref, uint8_t max_bwd_ref) const {
        std::print();
    }

    void ErrorLog::print_err_at_pos(size_t pos) const {

    }

    void ErrorLog::print_errs() const {

    }

    void ErrorLog::write_errs_to_log(std::ofstream& dest) const {
        
    }

}