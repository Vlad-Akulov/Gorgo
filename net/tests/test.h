// Minimal test harness: no dependencies, so the network library builds anywhere.
#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace gorgo::test {

struct Case {
    const char* name;
    std::function<void()> fn;
};

std::vector<Case>& registry();
void fail(const char* file, int line, const std::string& what);

struct Register {
    Register(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

}  // namespace gorgo::test

#define GORGO_CAT2(a, b) a##b
#define GORGO_CAT(a, b) GORGO_CAT2(a, b)

#define TEST(name)                                                                        \
    static void GORGO_CAT(test_fn_, name)();                                              \
    static ::gorgo::test::Register GORGO_CAT(test_reg_, name)(#name, GORGO_CAT(test_fn_, name)); \
    static void GORGO_CAT(test_fn_, name)()

#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) ::gorgo::test::fail(__FILE__, __LINE__, #cond);   \
    } while (0)

#define CHECK_EQ(a, b)                                                                                   \
    do {                                                                                                 \
        const auto& va_ = (a);                                                                           \
        const auto& vb_ = (b);                                                                           \
        if (!(va_ == vb_))                                                                               \
            ::gorgo::test::fail(__FILE__, __LINE__,                                                      \
                                std::string(#a " == " #b " (") + std::to_string(va_) + " vs " + std::to_string(vb_) + ")"); \
    } while (0)
