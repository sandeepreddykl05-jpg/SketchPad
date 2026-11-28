#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#include "sketchpad/Json.hpp"

using namespace sketchpad;

TEST(Json, ParsesScalarsAndNesting) {
    auto v = JsonValue::parse(R"( {"a": [1, 2.5, -3e2], "b": {"c": true, "d": null}, "s": "hi"} )");
    EXPECT_EQ(v.at("a").asArray().size(), 3u);
    EXPECT_DOUBLE_EQ(v.at("a").asArray()[1].asNumber(), 2.5);
    EXPECT_DOUBLE_EQ(v.at("a").asArray()[2].asNumber(), -300.0);
    EXPECT_TRUE(v.at("b").at("c").asBool());
    EXPECT_TRUE(v.at("b").at("d").isNull());
    EXPECT_EQ(v.at("s").asString(), "hi");
}

TEST(Json, StringEscapesAndUnicode) {
    auto v = JsonValue::parse(R"("a\"b\\c\n\u00e9\ud83d\ude00")");
    EXPECT_EQ(v.asString(), std::string("a\"b\\c\n\xC3\xA9\xF0\x9F\x98\x80"));
}

TEST(Json, DumpParseRoundTripOfNumbersIsExact) {
    const double values[] = {0.1, 1.0 / 3.0, -2.5e-300, 1e300, 123456789.123456789, 0.0};
    for (double d : values) {
        auto back = JsonValue::parse(JsonValue::number(d).dump());
        EXPECT_EQ(back.asNumber(), d);
    }
}

TEST(Json, DumpEscapesStrings) {
    EXPECT_EQ(JsonValue::string("a\"b\n").dump(), "\"a\\\"b\\n\"");
}

TEST(Json, DumpRejectsNonFiniteNumbers) {
    EXPECT_THROW(JsonValue::number(std::nan("")).dump(), JsonError);
    EXPECT_THROW(JsonValue::number(std::numeric_limits<double>::infinity()).dump(), JsonError);
}

TEST(Json, RejectsMalformedInput) {
    const char* bad[] = {"", "{", "[1,]", "{\"a\":}", "{\"a\" 1}", "[1 2]", "tru", "\"unterminated",
                         "{\"a\":1} extra", "01x", "-", "1.", "\"\\x\"", "[\"\\ud800\"]", "{'a':1}"};
    for (const char* s : bad) EXPECT_THROW(JsonValue::parse(s), JsonError);
}

TEST(Json, RejectsExcessiveNesting) {
    std::string deep(1000, '[');
    deep += std::string(1000, ']');
    EXPECT_THROW(JsonValue::parse(deep), JsonError);
}

TEST(Json, AccessorTypeMismatchThrows) {
    auto v = JsonValue::parse("[1]");
    EXPECT_THROW(v.asObject(), JsonError);
    EXPECT_THROW(v.asArray()[0].asString(), JsonError);
    EXPECT_THROW(JsonValue::parse("{}").at("missing"), JsonError);
    EXPECT_TRUE(JsonValue::parse("{}").get("missing") == nullptr);
}
