#pragma once
#include "json.hpp"

namespace json::detail {
std::vector<std::size_t> index(std::string_view input, Scanner scanner);
}
