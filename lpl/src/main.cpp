#include <array>
#include <charconv>
#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

struct CheckResult {
    bool valid = true;
    std::vector<std::string> errors;
    std::vector<int> content_ids;
    std::map<std::string, std::size_t> declaration_counts;
};

bool is_identifier_start(char value) {
    const auto byte = static_cast<unsigned char>(value);
    return std::isalpha(byte) != 0 || value == '_';
}

bool is_identifier_part(char value) {
    const auto byte = static_cast<unsigned char>(value);
    return std::isalnum(byte) != 0 || value == '_';
}

bool is_known_declaration(std::string_view word) {
    static constexpr std::array<std::string_view, 9> declarations{
        "TEXT", "IMAGE", "VIDEO", "AUDIO", "FOLDER",
        "ARCHIVE", "FRAME", "SUBCONTENT", "CONTENT"
    };

    for (const auto declaration : declarations) {
        if (word == declaration) {
            return true;
        }
    }
    return false;
}

void record_declaration(
    std::string_view word,
    std::string_view source,
    std::size_t after_word,
    CheckResult& result
) {
    std::size_t cursor = after_word;

    while (cursor < source.size() &&
           std::isspace(static_cast<unsigned char>(source[cursor])) != 0) {
        ++cursor;
    }

    const std::size_t number_start = cursor;
    while (cursor < source.size() &&
           std::isdigit(static_cast<unsigned char>(source[cursor])) != 0) {
        ++cursor;
    }

    if (number_start == cursor) {
        result.valid = false;
        result.errors.emplace_back(
            "Expected a numeric identifier after " + std::string(word) + "."
        );
        return;
    }

    int identifier = 0;
    const char* first = source.data() + number_start;
    const char* last = source.data() + cursor;
    const auto parsed = std::from_chars(first, last, identifier);

    if (parsed.ec != std::errc{} || parsed.ptr != last) {
        result.valid = false;
        result.errors.emplace_back(
            "Invalid numeric identifier after " + std::string(word) + "."
        );
        return;
    }

    if (word == "CONTENT") {
        result.content_ids.push_back(identifier);
    } else {
        ++result.declaration_counts[std::string(word)];
    }
}

CheckResult check_structure(std::string_view source) {
    CheckResult result;
    std::vector<char> bracket_stack;

    bool inside_string = false;
    bool escaped = false;
    std::size_t brace_depth = 0;

    for (std::size_t i = 0; i < source.size();) {
        const char current = source[i];

        // Payload blocks are opaque: their contents are not interpreted.
        // Nested braces are counted so a payload may contain brace-delimited data.
        if (brace_depth > 0) {
            if (current == '{') {
                ++brace_depth;
            } else if (current == '}') {
                --brace_depth;
            }
            ++i;
            continue;
        }

        if (inside_string) {
            if (escaped) {
                escaped = false;
            } else if (current == '\\') {
                escaped = true;
            } else if (current == '"') {
                inside_string = false;
            }
            ++i;
            continue;
        }

        if (current == '"') {
            inside_string = true;
            ++i;
            continue;
        }

        if (current == '{') {
            brace_depth = 1;
            ++i;
            continue;
        }

        if (current == '}') {
            result.valid = false;
            result.errors.emplace_back(
                "Found a closing brace without an opening brace."
            );
            ++i;
            continue;
        }

        if (current == '[') {
            bracket_stack.push_back('[');
            ++i;
            continue;
        }

        if (current == ']') {
            if (bracket_stack.empty()) {
                result.valid = false;
                result.errors.emplace_back(
                    "Found a closing square bracket without an opening bracket."
                );
            } else {
                bracket_stack.pop_back();
            }
            ++i;
            continue;
        }

        if (is_identifier_start(current)) {
            const std::size_t word_start = i;
            while (i < source.size() && is_identifier_part(source[i])) {
                ++i;
            }

            const std::string_view word = source.substr(word_start, i - word_start);
            if (is_known_declaration(word)) {
                record_declaration(word, source, i, result);
            }
            continue;
        }

        ++i;
    }

    if (inside_string) {
        result.valid = false;
        result.errors.emplace_back("A quoted string was not closed.");
    }

    if (brace_depth != 0) {
        result.valid = false;
        result.errors.emplace_back("A braced payload was not closed.");
    }

    if (!bracket_stack.empty()) {
        result.valid = false;
        result.errors.emplace_back("A square-bracket block was not closed.");
    }

    if (result.content_ids.empty()) {
        result.valid = false;
        result.errors.emplace_back("No CONTENT declaration was found.");
    }

    return result;
}

void print_usage() {
    std::cout
        << "LPL structural checker 0.1.0\n"
        << "Usage: lpl-check <file.lpl>\n"
        << "       lpl-check --help\n";
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        print_usage();
        return 0;
    }

    if (argc != 2) {
        print_usage();
        return 2;
    }

    const std::string path = argv[1];
    std::ifstream input(path, std::ios::binary);

    if (!input) {
        std::cerr << "Could not open file: " << path << '\n';
        return 2;
    }

    const std::string source(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>()
    );

    const CheckResult result = check_structure(source);

    if (!result.valid) {
        std::cerr << "LPL structure check: FAILED\n";
        for (const auto& error : result.errors) {
            std::cerr << "- " << error << '\n';
        }
        return 1;
    }

    std::cout << "LPL structure check: PASSED\n";
    std::cout << "CONTENT declarations: " << result.content_ids.size() << '\n';

    for (const auto& [name, count] : result.declaration_counts) {
        std::cout << name << " declarations: " << count << '\n';
    }

    std::cout
        << "This prototype checks basic structure only; it does not yet "
        << "decode media or execute LPL instructions.\n";

    return 0;
}
