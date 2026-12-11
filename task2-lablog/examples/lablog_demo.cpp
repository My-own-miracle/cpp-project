// Пример использования lablog как сторонней библиотеки.
//   lablog_demo [dir]   — открывает базу в dir (по умолчанию временный каталог),
//                         делает несколько операций и печатает состояние.
#include "lablog/lablog.hpp"

#include <filesystem>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    try {
        const std::filesystem::path dir =
            argc > 1 ? std::filesystem::path(argv[1])
                     : std::filesystem::temp_directory_path() / "lablog-demo";

        lablog::logger log(dir);

        const auto previous = log.record("sensor/temp", "21.5");
        if (previous.has_value()) {
            std::cout << "previous temp = " << *previous << '\n';
        }
        log.record("sensor/hum", "40");

        const auto temp = log.read("sensor/temp");
        if (temp.has_value()) {
            std::cout << "temp = " << *temp << '\n';
        }

        for (const auto& item : log) {
            std::cout << item.key << " = " << (item.value ? *item.value : "<none>") << '\n';
        }

        log.erase("sensor/hum");
        log.summary();
        std::cout << "size = " << log.size() << ", journal_size = " << log.journal_size() << '\n';
        return 0;
    } catch (const lablog::error& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
