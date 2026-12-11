// Пример использования jilog как сторонней библиотеки:
//   jilog_demo [file]   — читает файл (или stdin), печатает канонический вид.
#include "jilog/jilog.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

std::string read_all(std::istream& in) {
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

} // namespace

int main(int argc, char** argv) {
    try {
        std::string text;
        if (argc > 1) {
            std::ifstream file(argv[1], std::ios::binary);
            if (!file) {
                std::cerr << "не удалось открыть файл: " << argv[1] << '\n';
                return 2;
            }
            text = read_all(file);
        } else {
            text = read_all(std::cin);
        }

        const jilog::node value = jilog::reader{}.parse(text);
        jilog::writer::options options;
        options.pretty = true;
        std::cout << jilog::writer{options}.dump(value);
        return 0;
    } catch (const jilog::error& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
