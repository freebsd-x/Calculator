#pragma once

// What the calculator works out, from what's typed. No window in here.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace maths {

struct Answer {
    long double value = 0;
    std::string error;                  // "" : value is the answer
    bool        unfinished = false;     // "12+": not wrong, only not all of it yet
};

struct Options {
    bool degrees = true;
    // What the result before looked like, and what it was: 1/3 goes on as a third, not as
    // the digits that fit.
    std::string last_shown;
    long double last = 0;
};

// + − × ÷ ^ ! √ ( ) and functions. −2^2 is −4, 2π is 2×π, 200+10% is 220, 7 % 3 is 1 (what's
// left over), 1,000 is a thousand.
Answer evaluate(const std::string& text, const Options& how = {});
std::string shown(long double v);       // up to 15 digits

// Whole numbers of 64 bits, as programs have them: + - * / % and or xor not << >>, and
// 0x, 0b, 0o whatever `base` is.
struct Whole { int64_t value = 0; std::string error; bool unfinished = false; };
Whole evaluateWhole(const std::string& text, int base);
std::string inBase(int64_t v, int base);        // "FF"; below zero: its 64 bits, but for ten
std::string grouped(const std::string& digits, int every, char with);

struct Unit { const char* name; const char* symbol; long double factor, plus = 0; };   // base = v * factor + plus
struct Kind { const char* name; std::vector<Unit> units; };
const std::vector<Kind>& kinds();
long double convert(const Unit& from, const Unit& to, long double v);

}  // namespace maths
