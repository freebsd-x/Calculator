#include "../src/maths.h"
#include <gtest/gtest.h>

using namespace maths;

namespace {
std::string is(const std::string& s, bool degrees = true) {
    const Answer a = evaluate(s, {degrees, {}, 0});
    return a.error.empty() ? shown(a.value) : a.unfinished ? "…" : "! " + a.error;
}
std::string bits(const std::string& s, int base = 10) {
    const Whole w = evaluateWhole(s, base);
    return w.error.empty() ? std::to_string(w.value) : w.unfinished ? "…" : "! " + w.error;
}
}  // namespace

TEST(Sums, Order) {
    EXPECT_EQ("14", is("2+3*4"));
    EXPECT_EQ("-4", is("-2^2"));
    EXPECT_EQ("4", is("(-2)^2"));
    EXPECT_EQ("0.25", is("2^-2"));
    EXPECT_EQ("512", is("2^3^2"));
    EXPECT_EQ("-6", is("2*-3"));
    EXPECT_EQ("5", is("10-3-2"));
    EXPECT_EQ("2", is("12÷3÷2"));
    EXPECT_EQ("0.3", is("0.1+0.2"));
    EXPECT_EQ("0", is("0.1+0.2-0.3"));
    EXPECT_EQ("1000001", is("1,000,000+1"));
    EXPECT_EQ("42", is("12+30"));
    EXPECT_EQ("9", is("3²"));
    EXPECT_EQ("120", is("5!"));
    EXPECT_EQ("2500", is("2.5e3"));
}
TEST(Sums, WithoutASign) {
    EXPECT_EQ(is("2*π"), is("2π"));
    EXPECT_EQ("14", is("2(3+4)"));
    EXPECT_EQ("21", is("(3)(7)"));
    EXPECT_EQ(is("2*e"), is("2e"));
    EXPECT_EQ("1.5", is("3sin(30)"));
    EXPECT_EQ("3", is("√9"));
    EXPECT_EQ("6", is("2√9"));
}
TEST(Sums, Percent) {
    EXPECT_EQ("220", is("200+10%"));
    EXPECT_EQ("180", is("200-10%"));
    EXPECT_EQ("20", is("200*10%"));
    EXPECT_EQ("0.1", is("10%"));
    EXPECT_EQ("500", is("50/10%"));
    EXPECT_EQ("242", is("200+10%+10%"));
    EXPECT_EQ("200.3", is("200+10%*3"));
    EXPECT_EQ("1", is("7%3"));
    EXPECT_EQ("1", is("7 mod 3"));
    EXPECT_EQ("110", is("(50+50)+10%"));
}
TEST(Sums, Angles) {
    EXPECT_EQ("0", is("sin(180)"));
    EXPECT_EQ("0.5", is("sin 30"));
    EXPECT_EQ("1.5", is("sin 30 + 1"));
    EXPECT_EQ("0", is("cos(90)"));
    EXPECT_EQ("0.5", is("cos(60)"));
    EXPECT_EQ("0.5", is("cos(-60)"));
    EXPECT_EQ("-1", is("cos(180)"));
    EXPECT_EQ("1", is("tan(45)"));
    EXPECT_EQ("-1", is("tan(135)"));
    EXPECT_EQ("! There's no answer to that", is("tan(90)"));
    EXPECT_EQ("45", is("atan(1)"));
    EXPECT_EQ("0", is("sin(π)", false));
    EXPECT_EQ("1", is("sin(π/2)", false));
    EXPECT_EQ("0.25", is("sin(30)^2"));
}
TEST(Sums, Wrong) {
    EXPECT_EQ("! Nothing can be divided by 0", is("1/0"));
    EXPECT_EQ("! Nothing can be divided by 0", is("5 mod 0"));
    EXPECT_EQ("! There's no answer to that", is("sqrt(-1)"));
    EXPECT_EQ("! There's no answer to that", is("ln(0)"));
    EXPECT_EQ("! That's too big", is("10^5000"));
    EXPECT_EQ("! “!” is for whole numbers", is("2.5!"));
    EXPECT_EQ("! “hello” isn't known here", is("hello"));
    EXPECT_EQ("! “)” isn't known here", is("2)"));
    for (const char* s : {"12+", "2*", "sin(", "(", "-", "sqrt", "2^", "."}) EXPECT_EQ("…", is(s)) << s;
    EXPECT_EQ("5", is("(2+3"));
    EXPECT_EQ("! That's too deep", is(std::string(1000, '(') + "1"));
    EXPECT_EQ("! That's too deep", is(std::string(1000, '-') + "1"));
    EXPECT_EQ("! That's too long", is(std::string(5000, '1')));
}
TEST(Sums, GoesOnFromTheLast) {
    const long double third = evaluate("1/3").value;
    const std::string seen = shown(third);
    EXPECT_EQ("1", shown(evaluate(seen + "*3", {true, seen, third}).value));
    EXPECT_EQ("0.999999999999999", shown(evaluate(seen + "*3").value));
    const std::string less = shown(-third);
    EXPECT_EQ("-1", shown(evaluate(less + "*3", {true, less, -third}).value));
    EXPECT_EQ(less, shown(evaluate(less, {true, less, -third}).value));
    EXPECT_EQ("25", shown(evaluate("25", {true, "2", 2}).value));        // another number that starts so
    EXPECT_EQ("7", shown(evaluate("-3+10", {true, "-3", -3}).value));
    EXPECT_EQ("7", shown(evaluate("3+4", {true, "-3", -3}).value));
    EXPECT_EQ("2", shown(evaluate("5-3", {true, "5", 5}).value));
}
TEST(Sums, Shown) {
    EXPECT_EQ("9007199254740993", is("9007199254740992+1"));
    EXPECT_EQ("1e+20", is("10^20"));
    EXPECT_EQ("0", is("0*-1"));
}

TEST(Bits, AllOfIt) {
    EXPECT_EQ("255", bits("FF", 16));
    EXPECT_EQ("255", bits("0xff"));
    EXPECT_EQ("5", bits("101", 2));
    EXPECT_EQ("11", bits("0b", 16));                        // (B is a digit there: 0B)
    EXPECT_EQ("8", bits("12 and 8 or 0"));
    EXPECT_EQ("6", bits("5 xor 3"));
    EXPECT_EQ("-1", bits("not 0"));
    EXPECT_EQ("1024", bits("1 << 10"));
    EXPECT_EQ("1", bits("-1 >> 63"));
    EXPECT_EQ("3", bits("7/2"));
    EXPECT_EQ("1", bits("7 % 2"));
    EXPECT_EQ("-9223372036854775808", bits("9223372036854775807+1"));
    EXPECT_EQ("-9223372036854775808", bits("(0-9223372036854775807-1)/-1"));
    EXPECT_EQ("0", bits("5 % -1"));
    EXPECT_EQ("! That's more than 64 bits", bits("9223372036854775808"));
    EXPECT_EQ("! That's more than 64 bits", bits("1FFFFFFFFFFFFFFFF", 16));
    EXPECT_EQ("! “2” isn't a digit in base 2", bits("12", 2));
    EXPECT_EQ("! Nothing can be divided by 0", bits("1/0"));
    EXPECT_EQ("! A shift is by 0 to 63", bits("1<<64"));
    EXPECT_EQ("…", bits("5 +"));
    EXPECT_EQ("FFFFFFFFFFFFFFFF", inBase(-1, 16));
    EXPECT_EQ("0", inBase(0, 2));
    EXPECT_EQ("1 0000 1111", grouped("100001111", 4, ' '));
    EXPECT_EQ("-1,234", grouped("-1234", 3, ','));
}

TEST(Units, Known) {
    auto to = [](size_t kind, const char* a, const char* b, long double v) {
        const Unit *x = nullptr, *y = nullptr;
        for (const auto& u : kinds()[kind].units) { if (std::string(u.symbol) == a) x = &u; if (std::string(u.symbol) == b) y = &u; }
        return x && y ? shown(convert(*x, *y, v)) : "?";
    };
    EXPECT_EQ("2.54", to(0, "in", "cm", 1));
    EXPECT_EQ("1.609344", to(0, "mi", "km", 1));
    EXPECT_EQ("453.59237", to(1, "lb", "g", 1));
    EXPECT_EQ("212", to(2, "°C", "°F", 100));
    EXPECT_EQ("0", to(2, "°F", "°C", 32));
    EXPECT_EQ("-40", to(2, "°C", "°F", -40));
    EXPECT_EQ("99.1735537190083", to(3, "평", "m²", 30));
    EXPECT_EQ("3.785411784", to(4, "gal", "L", 1));
    EXPECT_EQ("100", to(5, "m/s", "km/h", 1000.0L / 36));
    EXPECT_EQ("1.073741824", to(6, "GiB", "GB", 1));
    for (const auto& k : kinds()) for (const auto& a : k.units) for (const auto& b : k.units) EXPECT_EQ("12.5", shown(convert(b, a, convert(a, b, 12.5L)))) << a.name << " " << b.name;
}
