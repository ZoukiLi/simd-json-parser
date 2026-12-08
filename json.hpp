#pragma once
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace json {
struct Number { std::string spelling; };
struct Value {
    using Array = std::vector<Value>;
    using Object = std::vector<std::pair<std::string, Value>>;
    std::variant<std::nullptr_t, bool, Number, std::string, Array, Object> data;
};
struct Error : std::runtime_error {
    std::size_t offset;
    Error(std::size_t at, const char* reason) : std::runtime_error(reason), offset(at) {}
};
enum class Scanner { simd, scalar };
Value parse(std::string_view input, Scanner scanner = Scanner::simd);
std::string stringify(const Value& value);
}
