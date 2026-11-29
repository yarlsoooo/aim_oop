#include "app/application.hpp"

#include "app/cli.hpp"

#include <cctype>
#include <iostream>
#include <string>

namespace app {
namespace {

bool is_space(char character) {
    return std::isspace(static_cast<unsigned char>(character)) != 0;
}

std::string trimmed(const std::string& text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && is_space(text[begin])) {
        ++begin;
    }
    while (end > begin && is_space(text[end - 1])) {
        --end;
    }
    return text.substr(begin, end - begin);
}

bool has_no_edge_whitespace(const std::string& text) {
    if (text.empty()) {
        return false;
    }
    return !is_space(text.front()) && !is_space(text.back());
}

}  // namespace

std::string normalize_sku(const std::string& sku) {
    std::string normalized = trimmed(sku);
    for (char& character : normalized) {
        character = static_cast<char>(
            std::toupper(static_cast<unsigned char>(character)));
    }
    return normalized;
}

bool valid_station_id(const std::string& station_id) {
    return has_no_edge_whitespace(station_id);
}

bool valid_order_id(const std::string& order_id) {
    return has_no_edge_whitespace(order_id);
}

int run() {
    std::cout << "Use the ROS 2 demo package for the end-to-end runtime.\n";
    return 0;
}

int print_trace(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--trace") {
        std::cout << "TRACE command is reserved for grading\n";
        return 0;
    }
    return run();
}

}  // namespace app
