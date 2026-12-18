#include <doctest.h>

#include "jilog/error.hpp"
#include "jilog/node.hpp"
#include "jilog/reader.hpp"
#include "jilog/writer.hpp"

#include <cstddef>
#include <random>
#include <string>

using jilog::node;
using jilog::reader;
using jilog::writer;

TEST_CASE("fuzz: 10000 мутаций валидного ЖИ-1 не роняют библиотеку") { // §6.3, C9
    const std::string base =
        R"({"sensor":"t-04","readings":[1,2.5,-3],"meta":{"unit":"\u00b0C"},"ok":true})";
    std::mt19937 rng(12345u);

    int succeeded = 0;
    int rejected = 0;

    for (int iteration = 0; iteration < 10000; ++iteration) {
        std::string mutated = base;
        const int operations = 1 + static_cast<int>(rng() % 3u);
        for (int op_index = 0; op_index < operations; ++op_index) {
            const unsigned op = rng() % 4u;
            if (op == 0u && !mutated.empty()) {
                const std::size_t pos = static_cast<std::size_t>(rng()) % mutated.size();
                mutated.erase(pos, 1);
            } else if (op == 1u) {
                const std::size_t pos =
                    mutated.empty() ? 0 : static_cast<std::size_t>(rng()) % (mutated.size() + 1);
                mutated.insert(mutated.begin() + static_cast<std::ptrdiff_t>(pos),
                               static_cast<char>(rng() % 256u));
            } else if (op == 2u && !mutated.empty()) {
                const std::size_t pos = static_cast<std::size_t>(rng()) % mutated.size();
                const std::size_t length =
                    1 + static_cast<std::size_t>(rng()) % (mutated.size() - pos);
                mutated.insert(pos, mutated.substr(pos, length));
            } else if (!mutated.empty()) {
                const std::size_t keep = static_cast<std::size_t>(rng()) % mutated.size();
                mutated.resize(keep);
            }
        }

        try {
            const node value = reader{}.parse(mutated);
            ++succeeded;
            const std::string dumped = writer{}.dump(value);
            CHECK_NOTHROW(reader{}.parse(dumped));
        } catch (const jilog::error&) {
            ++rejected;
        } catch (const std::exception& error) {
            FAIL("неожиданный тип исключения: ", error.what());
        }
    }

    CHECK(succeeded + rejected == 10000);
    CHECK(succeeded > 0); // часть мутаций обязана оставаться валидной
}
