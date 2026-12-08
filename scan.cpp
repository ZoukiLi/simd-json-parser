#include "scan.hpp"
#include <bit>
#include <cstdint>
#include <emmintrin.h>

namespace json::detail {
using Mask = std::uint32_t;
struct Masks { Mask quotes{}, slashes{}, punctuation{}; };

static Masks classify16(const char* p) {
    const auto bytes = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
    auto eq = [&](char c) { return _mm_cmpeq_epi8(bytes, _mm_set1_epi8(c)); };
    auto pair = [&](char a, char b) { return _mm_or_si128(eq(a), eq(b)); };
    const auto punctuation = _mm_or_si128(pair('{', '}'),
        _mm_or_si128(pair('[', ']'), pair(':', ',')));
    return {Mask(_mm_movemask_epi8(eq('"'))), Mask(_mm_movemask_epi8(eq('\\'))),
            Mask(_mm_movemask_epi8(punctuation))};
}

static Masks classify_scalar(std::string_view block) {
    Masks m;
    for (std::size_t i = 0; i < block.size(); ++i) {
        const Mask bit = 1u << i;
        switch (block[i]) {
        case '"': m.quotes |= bit; break;
        case '\\': m.slashes |= bit; break;
        case '{': case '}': case '[': case ']': case ':': case ',': m.punctuation |= bit;
        }
    }
    return m;
}

std::vector<std::size_t> index(std::string_view input, Scanner scanner) {
    std::vector<std::size_t> out;
    bool in_string = false, odd_slashes = false;
    for (std::size_t base = 0; base < input.size(); base += 16) {
        auto block = input.substr(base, 16);
        auto m = block.size() == 16 && scanner == Scanner::simd
            ? classify16(block.data()) : classify_scalar(block);
        Mask quotes = m.quotes;
        if (m.slashes || odd_slashes) {
            for (std::size_t i = 0; i < block.size(); ++i) {
                const Mask bit = 1u << i;
                if (m.slashes & bit) {
                    odd_slashes = !odd_slashes;
                } else {
                    if (odd_slashes) quotes &= ~bit;
                    odd_slashes = false;
                }
            }
        }
        Mask inside = quotes;
        inside ^= inside << 1;
        inside ^= inside << 2;
        inside ^= inside << 4;
        inside ^= inside << 8;
        if (in_string) inside = ~inside;
        in_string = (inside >> (block.size() - 1)) & 1u;
        for (Mask bits = quotes | (m.punctuation & ~inside); bits; bits &= bits - 1)
            out.push_back(base + std::countr_zero(bits));
    }
    return out;
}
}
