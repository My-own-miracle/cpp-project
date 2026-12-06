#include <doctest.h>

#include "test_util.hpp"

#include "jilog/error.hpp"
#include "jilog/reader.hpp"

#include <string>

using jilog::reader;
using jilog::syntax_error;
using testutil::expect_syntax_at;

namespace {

const char* const kKd1 = R"({
  "sensor" : "t-04" ,
  "readings" : [ 1 , 2.50e1 , -0 ] ,
  "meta" : { "unit" : "\u00b0C" , "unit" : "\u00b0K" } ,
  "ok" : true
})";

const char* const kKd2 = R"([
  1, 2, // три
])";

} // namespace

TEST_CASE("control_doc_1: B=2, повтор ключа unit на (4,35)") { // §6.1.9, §5.1
    try {
        reader{}.parse(kKd1);
        FAIL("ожидалось syntax_error для КД-1");
    } catch (const syntax_error& error) {
        CHECK(error.where().line == 4);
        CHECK(error.where().column == 35);
        CHECK(std::string(error.what()) ==
              "ЖИ-1: строка 4, столбец 35: недопустим повтор ключа таблицы");
    }
    // Та же координата через общий помощник.
    expect_syntax_at([] { reader{}.parse(kKd1); }, 4, 35);
}

TEST_CASE("control_doc_2: C=0, '//' недопустим на (2,9)") { // §6.1.9, §5.1
    try {
        reader{}.parse(kKd2);
        FAIL("ожидалось syntax_error для КД-2");
    } catch (const syntax_error& error) {
        CHECK(error.where().line == 2);
        CHECK(error.where().column == 9);
        CHECK(std::string(error.what()) == "ЖИ-1: строка 2, столбец 9: недопустим символ '/'");
    }
    expect_syntax_at([] { reader{}.parse(kKd2); }, 2, 9);
}
