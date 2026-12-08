#include "scan.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>

// Both backends see the same bytes, parser and allocator. Alternate measured order.
int main() {
    std::string input = "[";
    constexpr unsigned rows = 40000;
    for (unsigned i = 0; i < rows; ++i) {
        if (i) input += ',';
        input += R"({"id":)" + std::to_string(i) +
                 R"(,"label":"sensor alpha","values":[1.25,-2,3e4],"active":true})";
    }
    input += ']';
    for (bool dom : {false, true}) {
        std::array<std::array<double, 9>, 2> rates{};
        for (unsigned round = 0; round <= 9; ++round) {
            for (unsigned step = 0; step < 2; ++step) {
                auto mode = (step + round) % 2;
                auto scanner = mode ? json::Scanner::simd : json::Scanner::scalar;
                auto start = std::chrono::steady_clock::now();
                if (dom) {
                    auto value = json::parse(input, scanner);
                    if (std::get<json::Value::Array>(value.data).size() != rows) return 1;
                } else if (json::detail::index(input, scanner).empty()) return 1;
                auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start);
                if (round) rates[mode][round - 1] = input.size() / elapsed.count() / 1e6;
            }
        }
        for (auto& sample : rates) std::sort(sample.begin(), sample.end());
        std::cout << (dom ? "parse+destroy" : "scan") << ", " << input.size()
                  << " bytes, scalar " << rates[0][4] << " MB/s, SSE2 "
                  << rates[1][4] << " MB/s\n";
    }
}
