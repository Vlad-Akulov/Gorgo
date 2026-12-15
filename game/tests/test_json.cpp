#include "gorgo/game/json.h"
#include "test.h"

using namespace gorgo::game;

TEST(json_parses_values) {
    std::string err;
    auto j = Json::parse(R"({"a":[1,2.5,"x\u00e9"],"b":true,"c":null})", &err);
    CHECK(j.has_value());
    CHECK(j->find("b")->as_bool().value());
    CHECK(j->find("c")->is_null());
    const auto* a = j->find("a")->as_array();
    CHECK(a && a->size() == 3);
    CHECK_EQ((*a)[0].as_int().value(), 1);
    CHECK(!(*a)[1].as_int().has_value());
    CHECK(*(*a)[2].as_string() == "x\xc3\xa9");
}

TEST(json_rejects_bad_input) {
    const char* bad[] = {"", "{", "[1,]", "{\"a\":1,}", "{\"a\":1,\"a\":2}", "01", "// c\n1", "[1] x", "\"\\q\"", "nul", "{'a':1}", "[1e]"};
    for (const char* t : bad) {
        std::string err;
        CHECK(!Json::parse(t, &err).has_value());
        CHECK(!err.empty());
    }
}

TEST(json_limits_nesting) {
    std::string deep(200, '[');
    deep += std::string(200, ']');
    CHECK(!Json::parse(deep).has_value());
    std::string ok(60, '[');
    ok += std::string(60, ']');
    CHECK(Json::parse(ok).has_value());
}
