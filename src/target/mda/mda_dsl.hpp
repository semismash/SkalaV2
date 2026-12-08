#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../../core/target.hpp"

namespace mda_mod::dsl {

    /*
        Tiny helpers so the MDA tables read like the ISA documents instead of like nested braces.
        They only build target_mod data, there is no logic in here and nothing in core depends on it.
        (If you like how this reads, most of it can move into core as a generic target DSL later.)
    */

    using namespace target_mod;

    // <---------- ENCODING PIECES ---------->

    // bit range written the way isa.yaml writes it ("hi:lo"), EncRange itself is {lo, hi}
    inline EncRange bits(uint16_t hi, uint16_t lo) { return EncRange{lo, hi}; }
    inline EncRange bit(uint16_t position) { return EncRange{position, position}; }

    inline EncPattern fixed(EncRange range, uint64_t value) { return FixedEnc{range, value}; }

    // unsigned field, ranges are listed MSB range first
    inline EncPattern field_u(FieldID id, std::vector<EncRange> ranges) {
        return FieldEnc{id, std::move(ranges), false, false, 1, 0, false};
    }
    inline EncPattern field_s(FieldID id, std::vector<EncRange> ranges) {
        return FieldEnc{id, std::move(ranges), true, false, 1, 0, false};
    }
    // encoded = operand - bias
    inline EncPattern field_biased(FieldID id, std::vector<EncRange> ranges, int64_t bias) {
        return FieldEnc{id, std::move(ranges), false, false, 1, bias, false};
    }
    // signed distance in instruction addresses from the next instruction (pc_base = 1)
    inline EncPattern field_pc_relative(FieldID id, std::vector<EncRange> ranges, bool imem_wrap = false) {
        return FieldEnc{id, std::move(ranges), true, true, 1, 0, imem_wrap};
    }

    // <---------- TOKEN PIECES ---------->

    inline TokenPattern kw(KeywordID id) { return PatternKeyword{id}; }
    inline TokenPattern group(KwGroupID group_id, FieldID field) { return PatternGroup{group_id, field}; }
    inline TokenPattern value(FieldID field) { return PatternValue{field}; }
    inline TokenPattern punct(std::string text) { return PatternPunct{std::move(text)}; }
    inline TokenPattern comma() { return PatternPunct{","}; }

    // <---------- PSEUDO EXPANSION PIECES ---------->

    inline FieldAssignment copy(FieldID target, FieldID source) { return {target, UseField{source, std::nullopt}}; }
    inline FieldAssignment copy_slice(FieldID target, FieldID source, uint8_t lo, uint8_t width) {
        return {target, UseField{source, Slice{lo, width}}};
    }
    inline FieldAssignment set(FieldID target, types_mod::Num number) { return {target, UseConstant{number}}; }
    inline FieldAssignment to_local(FieldID target, uint8_t label_index) { return {target, UseLocalLabel{label_index}}; }

    inline InstEmit emit(InstructionID id, std::vector<FieldAssignment> assignments, std::optional<uint8_t> label_here = std::nullopt) {
        return InstEmit{id, std::move(assignments), label_here};
    }

    inline PseudoExpansion expansion(std::vector<InstEmit> insts, std::vector<Condition> conditions = {}, std::vector<uint8_t> labels_at_end = {}) {
        return PseudoExpansion{std::move(conditions), std::move(insts), std::move(labels_at_end)};
    }

    inline void append(std::vector<InstEmit>& destination, std::vector<InstEmit> source) {
        for (InstEmit& item : source) { destination.push_back(std::move(item)); }
    }

}
