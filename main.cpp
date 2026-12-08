#include "json.hpp"
#include <fstream>
#include <iostream>
#include <iterator>

int main(int argc, char** argv) {
    json::Scanner scanner = json::Scanner::simd;
    bool check = false;
    const char* path = nullptr;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--scalar") scanner = json::Scanner::scalar;
        else if (arg == "--check") check = true;
        else if (!path && !arg.starts_with('-')) path = argv[i];
        else { std::cerr << "usage: json_parse [--scalar] [--check] [file]\n"; return 2; }
    }
    std::ifstream file;
    if (path) {
        file.open(path, std::ios::binary);
        if (!file) { std::cerr << "cannot open file\n"; return 2; }
    }
    std::istream& source = path ? static_cast<std::istream&>(file) : std::cin;
    try {
        std::string input{std::istreambuf_iterator<char>(source), {}};
        auto root = json::parse(input, scanner);
        if (!check) std::cout << json::stringify(root) << '\n';
    } catch (const json::Error& e) {
        std::cerr << "byte " << e.offset << ": " << e.what() << '\n';
        return 1;
    }
}
