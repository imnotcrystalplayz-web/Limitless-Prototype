#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct Node {
    std::string kind;
    int id = 0;
    std::string name;
    std::string payload;
    std::vector<Node> children;
};

class Parser {
public:
    explicit Parser(std::string source) : source_(std::move(source)) {}

    bool parse(std::vector<Node>& nodes) {
        while (true) {
            skip_space();
            if (at_end()) return errors_.empty() && !nodes.empty();

            if (!consume_word("CONTENT")) {
                error("Expected CONTENT at the start of a content entry.");
                return false;
            }

            int content_id = 0;
            if (!number(content_id)) {
                error("Expected a numeric identifier after CONTENT.");
                return false;
            }

            Node content;
            content.kind = "CONTENT";
            content.id = content_id;

            if (!parse_entry(content.children)) return false;
            nodes.push_back(std::move(content));
        }
    }

    const std::vector<std::string>& errors() const { return errors_; }

private:
    std::string source_;
    std::size_t pos_ = 0;
    std::vector<std::string> errors_;

    bool at_end() const { return pos_ >= source_.size(); }

    void skip_space() {
        while (!at_end() &&
               std::isspace(static_cast<unsigned char>(source_[pos_])) != 0) ++pos_;
    }

    void error(const std::string& message) {
        errors_.push_back(message + " (byte " + std::to_string(pos_) + ")");
    }

    bool consume_word(std::string_view expected) {
        skip_space();
        if (source_.compare(pos_, expected.size(), expected) != 0) return false;
        const std::size_t end = pos_ + expected.size();
        if (end < source_.size() &&
            (std::isalnum(static_cast<unsigned char>(source_[end])) || source_[end] == '_')) {
            return false;
        }
        pos_ = end;
        return true;
    }

    bool number(int& value) {
        skip_space();
        const std::size_t start = pos_;
        while (!at_end() &&
               std::isdigit(static_cast<unsigned char>(source_[pos_])) != 0) ++pos_;
        if (start == pos_) return false;
        try {
            value = std::stoi(source_.substr(start, pos_ - start));
        } catch (...) {
            error("Numeric identifier is outside the supported range.");
            return false;
        }
        return true;
    }

    bool quoted(std::string& value) {
        skip_space();
        if (at_end() || source_[pos_] != '"') return false;
        ++pos_;
        while (!at_end()) {
            char c = source_[pos_++];
            if (c == '"') return true;
            if (c == '\\' && !at_end()) {
                value.push_back(source_[pos_++]);
            } else {
                value.push_back(c);
            }
        }
        error("Quoted name was not closed.");
        return false;
    }

    bool payload(std::string& value) {
        skip_space();
        if (at_end() || source_[pos_] != '{') {
            error("Expected a braced payload block.");
            return false;
        }
        const std::size_t begin = ++pos_;
        std::size_t depth = 1;
        while (!at_end()) {
            const char c = source_[pos_++];
            if (c == '{') ++depth;
            if (c == '}' && --depth == 0) {
                value = source_.substr(begin, pos_ - begin - 1);
                return true;
            }
        }
        error("Braced payload block was not closed.");
        return false;
    }

    bool open_square() {
        skip_space();
        if (at_end() || source_[pos_] != '[') {
            error("Expected '['.");
            return false;
        }
        ++pos_;
        return true;
    }

    bool close_square() {
        skip_space();
        if (at_end() || source_[pos_] != ']') {
            error("Expected ']'.");
            return false;
        }
        ++pos_;
        return true;
    }

    bool parse_entry(std::vector<Node>& output) {
        skip_space();
        const std::size_t start = pos_;
        while (!at_end() &&
               (std::isalpha(static_cast<unsigned char>(source_[pos_])) || source_[pos_] == '_')) ++pos_;
        if (start == pos_) {
            error("Expected a content declaration after CONTENT.");
            return false;
        }

        Node node;
        node.kind = source_.substr(start, pos_ - start);

        if (!number(node.id)) {
            error("Expected a numeric identifier after " + node.kind + ".");
            return false;
        }

        if (node.kind == "TEXT" || node.kind == "IMAGE" || node.kind == "AUDIO") {
            if (!payload(node.payload)) return false;
        } else if (node.kind == "VIDEO") {
            if (!parse_video(node)) return false;
        } else if (node.kind == "FOLDER" || node.kind == "ARCHIVE") {
            if (node.kind == "FOLDER") {
                skip_space();
                if (!at_end() && source_[pos_] == ',') {
                    ++pos_;
                    if (!consume_word("NAME") || !quoted(node.name)) {
                        error("Expected , NAME followed by a quoted folder name.");
                        return false;
                    }
                }
            }
            if (!parse_container(node)) return false;
        } else {
            error("Unsupported declaration '" + node.kind + "' in this LPL draft.");
            return false;
        }

        output.push_back(std::move(node));
        return true;
    }

    bool parse_video(Node& video) {
        if (!open_square()) return false;
        while (true) {
            skip_space();
            if (!at_end() && source_[pos_] == ']') break;
            if (!consume_word("FRAME")) {
                error("Expected FRAME inside VIDEO.");
                return false;
            }
            Node frame;
            frame.kind = "FRAME";
            if (!number(frame.id) || !payload(frame.payload)) return false;
            video.children.push_back(std::move(frame));
            skip_space();
            if (!at_end() && source_[pos_] == ';') ++pos_;
        }
        return close_square();
    }

    bool parse_container(Node& container) {
        if (!open_square()) return false;
        while (true) {
            skip_space();
            if (!at_end() && source_[pos_] == ']') break;
            if (!consume_word("SUBCONTENT")) {
                error("Expected SUBCONTENT inside " + container.kind + ".");
                return false;
            }
            int subcontent_id = 0;
            if (!number(subcontent_id) || !open_square()) return false;
            Node subcontent;
            subcontent.kind = "SUBCONTENT";
            subcontent.id = subcontent_id;
            while (true) {
                skip_space();
                if (!at_end() && source_[pos_] == ']') break;
                if (!consume_word("CONTENT")) {
                    error("Expected CONTENT inside SUBCONTENT.");
                    return false;
                }
                int content_id = 0;
                if (!number(content_id)) {
                    error("Expected a numeric identifier after CONTENT.");
                    return false;
                }
                Node content;
                content.kind = "CONTENT";
                content.id = content_id;
                if (!parse_entry(content.children)) return false;
                subcontent.children.push_back(std::move(content));
            }
            if (!close_square()) return false;
            container.children.push_back(std::move(subcontent));
        }
        return close_square();
    }
};

void count_nodes(const Node& node, std::map<std::string, std::size_t>& counts) {
    ++counts[node.kind];
    for (const auto& child : node.children) count_nodes(child, counts);
}

void print_usage() {
    std::cout << "LPL engine 0.2.0\n"
              << "Usage: lpl <file.lpl>\n"
              << "       lpl --help\n";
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

    std::string source((std::istreambuf_iterator<char>(input)),
                       std::istreambuf_iterator<char>());
    Parser parser(std::move(source));
    std::vector<Node> document;
    if (!parser.parse(document)) {
        std::cerr << "LPL parse: FAILED\n";
        for (const auto& message : parser.errors()) std::cerr << "- " << message << '\n';
        return 1;
    }

    std::map<std::string, std::size_t> counts;
    for (const auto& node : document) count_nodes(node, counts);

    std::cout << "LPL parse: PASSED\n"
              << "Top-level CONTENT entries: " << document.size() << '\n';
    for (const auto& [kind, count] : counts) {
        std::cout << kind << ": " << count << '\n';
    }
    std::cout << "The engine parsed the LPL structure and retained payload data in memory.\n";
    std::cout << "Media decoding and command execution are not part of this version.\n";
    return 0;
}
