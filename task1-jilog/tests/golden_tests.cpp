#include <doctest.h>

#include "jilog/node.hpp"
#include "jilog/reader.hpp"
#include "jilog/writer.hpp"

#include <string>

using jilog::node;
using jilog::reader;
using jilog::writer;

namespace {

std::string compact(const std::string& text) {
    return writer{}.dump(reader{}.parse(text));
}

std::string pretty(const std::string& text) {
    writer::options options;
    options.pretty = true;
    return writer{options}.dump(reader{}.parse(text));
}

} // namespace

TEST_CASE("golden g1-g7: вариантонезависимые примеры") { // §6.1.19, §5.2
    CHECK(compact("null") == "null");                    // g1
    CHECK(compact("true") == "true");                    // g2
    CHECK(compact("[]") == "[]");                        // g3
    CHECK(compact("{}") == "{}");

    const std::string g4_expected = "{\n"
                                    "  \"a\": [\n"
                                    "    1,\n"
                                    "    2\n"
                                    "  ],\n"
                                    "  \"b\": null\n"
                                    "}\n";
    CHECK(pretty("{\"a\":[1,2],\"b\":null}") == g4_expected); // g4

    CHECK(compact(R"("A\n\\")") == R"("A\n\\")"); // g5
    CHECK(compact(R"("\/")") == "\"/\"");         // g6
    CHECK(compact("-12") == "-12");               // g7
}
