#include "maths.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace maths {

namespace {

constexpr int kDeepest = 200;
constexpr long double kPi = 3.141592653589793238462643383279502884L, kE = 2.718281828459045235360287471352662498L;

struct Unfinished : std::runtime_error { Unfinished() : std::runtime_error("There's something missing at the end") {} };
[[noreturn]] void fail(const std::string& s) { throw std::runtime_error(s); }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

std::string plain(std::string s) {                       // the signs people see, as the ones read here
    static const std::pair<const char*, const char*> kSigns[] = {
        {"×", "*"}, {"÷", "/"}, {"−", "-"}, {"–", "-"}, {"·", "*"}, {"²", "^2"}, {"³", "^3"}, {"π", " pi "}, {"√", " sqrt "}, {"°", " "}, {" ", " "}, {"\t", " "}};
    for (const auto& [from, to] : kSigns)
        for (size_t at = 0; (at = s.find(from, at)) != std::string::npos; at += std::strlen(to)) s.replace(at, std::strlen(from), to);
    return s;
}

struct Reader {
    const std::string& s;
    size_t at = 0;
    int deep = 0;

    void skip() { while (at < s.size() && s[at] == ' ') ++at; }
    char peek() { skip(); return at < s.size() ? s[at] : '\0'; }
    bool take(char c) { if (peek() != c) return false; ++at; return true; }
    bool word(const char* w) {
        skip();
        const size_t n = std::strlen(w);
        if (at + n > s.size() || ::strncasecmp(s.c_str() + at, w, n) != 0 || (at + n < s.size() && letter(s[at + n]))) return false;
        at += n;
        return true;
    }
    [[noreturn]] void lost() {
        if (peek() == '\0') throw Unfinished();
        size_t n = 1;
        while (at + n < s.size() && ((static_cast<unsigned char>(s[at + n]) & 0xC0) == 0x80 || (letter(s[at]) && letter(s[at + n]) && n < 12))) ++n;
        fail("“" + s.substr(at, n) + "” isn't known here");
    }
    struct Deeper {
        int& d;
        explicit Deeper(int& x) : d(x) { if (++d > kDeepest) { --d; fail("That's too deep"); } }
        ~Deeper() { --d; }
    };
};

struct Sum : Reader {
    const Options& how;
    Sum(const std::string& text, const Options& o) : Reader{text}, how(o) {}

    // Whole quarters of a circle come out exact: sin 180 is 0.
    static long double sine(long double deg) {
        const long double r = std::remainder(deg, 360.0L);
        if (r == 0 || std::fabs(r) == 180) return 0;
        if (std::fabs(r) == 90) return r > 0 ? 1 : -1;
        if (std::fabs(r) == 30 || std::fabs(r) == 150) return r > 0 ? 0.5L : -0.5L;
        return std::sin(r * kPi / 180);
    }
    long double angle(long double x) const { return how.degrees ? x : x * 180 / kPi; }
    long double back(long double rad) const { return how.degrees ? rad * 180 / kPi : rad; }
    // Radians are asked as they are; what's only rounding (sin π) is nothing.
    static long double near(long double v) { return std::fabs(v) < 1e-17L ? 0 : v; }
    long double sin(long double x) const { return how.degrees ? sine(x) : near(std::sin(x)); }
    long double cos(long double x) const { return how.degrees ? sine(std::fabs(std::remainder(x, 360.0L)) + 90) : near(std::cos(x)); }

    static long double good(long double v) {
        if (std::isnan(v)) fail("There's no answer to that");
        if (std::isinf(v)) fail("That's too big");
        return v;
    }

    long double number() {
        if (at == 0 && !how.last_shown.empty() && s.starts_with(how.last_shown)) {
            const size_t n = how.last_shown.size();
            if (n == s.size() || !(digit(s[n]) || s[n] == '.' || s[n] == ',' || s[n] == 'e' || s[n] == 'E')) { at = n; return how.last; }
        }
        if (s.compare(at, 2, "0x") == 0 || s.compare(at, 2, "0b") == 0) {
            const int base = s[at + 1] == 'x' ? 16 : 2;
            char* end = nullptr;
            const char* from = s.c_str() + at + 2;
            const unsigned long long v = std::isxdigit(static_cast<unsigned char>(*from)) ? std::strtoull(from, &end, base) : 0;
            if (!end || end == from) throw Unfinished();
            at = static_cast<size_t>(end - s.c_str());
            return static_cast<long double>(v);
        }
        std::string d;
        while (at < s.size() && (digit(s[at]) || (s[at] == ',' && !d.empty() && at + 1 < s.size() && digit(s[at + 1])))) { if (s[at] != ',') d += s[at]; ++at; }
        if (at < s.size() && s[at] == '.') { d += s[at++]; while (at < s.size() && digit(s[at])) d += s[at++]; }
        if (d.empty() || d == ".") { if (d == "." && at >= s.size()) throw Unfinished(); lost(); }
        if (at < s.size() && (s[at] == 'e' || s[at] == 'E')) {                    // (2e is 2×e)
            size_t k = at + 1;
            if (k < s.size() && (s[k] == '+' || s[k] == '-')) ++k;
            if (k < s.size() && digit(s[k])) { d += s.substr(at, k - at); at = k; while (at < s.size() && digit(s[at])) d += s[at++]; }
        }
        return good(std::strtold(d.c_str(), nullptr));
    }

    long double primary() {
        const Deeper deeper(deep);
        if (take('(')) {
            const long double v = expr();
            if (!take(')') && peek() != '\0') lost();      // (one left open at the end is closed there)
            return v;
        }
        using F = long double (*)(const Sum&, long double);
        static const std::pair<const char*, F> kFunctions[] = {
            {"asin", [](const Sum& t, long double x) { return t.back(std::asin(x)); }}, {"acos", [](const Sum& t, long double x) { return t.back(std::acos(x)); }},
            {"atan", [](const Sum& t, long double x) { return t.back(std::atan(x)); }},
            {"sinh", [](const Sum&, long double x) { return std::sinh(x); }}, {"cosh", [](const Sum&, long double x) { return std::cosh(x); }}, {"tanh", [](const Sum&, long double x) { return std::tanh(x); }},
            {"sin", [](const Sum& t, long double x) { return t.sin(x); }}, {"cos", [](const Sum& t, long double x) { return t.cos(x); }},
            {"tan", [](const Sum& t, long double x) { const long double c = t.cos(x); return c == 0 ? NAN : t.how.degrees && std::fabs(std::remainder(x, 180.0L)) == 45 ? std::copysign(1.0L, std::remainder(x, 180.0L)) : t.sin(x) / c; }},
            {"sqrt", [](const Sum&, long double x) { return std::sqrt(x); }}, {"cbrt", [](const Sum&, long double x) { return std::cbrt(x); }},
            {"ln", [](const Sum&, long double x) { return x == 0 ? NAN : std::log(x); }}, {"log2", [](const Sum&, long double x) { return x == 0 ? NAN : std::log2(x); }},
            {"log", [](const Sum&, long double x) { return x == 0 ? NAN : std::log10(x); }}, {"exp", [](const Sum&, long double x) { return std::exp(x); }},
            {"abs", [](const Sum&, long double x) { return std::fabs(x); }}, {"ceil", [](const Sum&, long double x) { return std::ceil(x); }},
            {"floor", [](const Sum&, long double x) { return std::floor(x); }}, {"round", [](const Sum&, long double x) { return std::round(x); }}};
        for (const auto& [name, f] : kFunctions)
            if (word(name)) {
                // With brackets its own; without, what follows up to the next sign: sin 30 + 1.
                const long double x = peek() == '(' ? primary() : signedPower();
                return good(f(*this, x));
            }
        if (word("pi")) return kPi;
        if (word("e")) return kE;
        skip();
        return number();
    }
    long double after() {                                  // 5!
        long double v = primary();
        while (take('!')) {
            if (v < 0 || v != std::floor(v)) fail("“!” is for whole numbers");
            if (v > 1700) fail("That's too big");
            long double f = 1;
            for (int i = 2; i <= static_cast<int>(v); ++i) f *= i;
            v = good(f);
        }
        return v;
    }
    long double power() {                                  // 2^3^2 is 2^9
        const long double v = after();
        return take('^') ? good(std::pow(v, signedPower())) : v;
    }
    long double signedPower() {
        const Deeper deeper(deep);
        if (take('-')) return -signedPower();
        if (take('+')) return signedPower();
        return power();
    }
    bool starts() {                                        // something to multiply by, without a sign
        const char c = peek();
        return digit(c) || c == '.' || c == '(' || (letter(c) && ::strncasecmp(s.c_str() + at, "mod", 3) != 0);
    }
    // Whether a % here is "of a hundred": nothing follows that it could divide by.
    bool percent() {
        if (peek() != '%') return false;
        const size_t was = at++;
        const bool yes = !starts();
        if (!yes) at = was;
        return yes;
    }
    // `share`: the sum so far, which a lone "10%" is taken of: 200 + 10%.
    long double term(const long double* share) {
        long double v = signedPower();
        bool alone = true;
        for (;;) {
            if (percent()) { v = alone && share && !strongSign() ? *share * v / 100 : v / 100; alone = false; continue; }
            alone = false;
            if (take('*')) v *= signedPower();
            else if (take('/')) { const long double d = signedPower(); if (percentLater()) { v /= d / 100; continue; } if (d == 0) fail("Nothing can be divided by 0"); v /= d; }
            else if (peek() == '%' || word("mod")) { take('%'); const long double d = signedPower(); if (d == 0) fail("Nothing can be divided by 0"); v = std::fmod(v, d); }
            else if (starts()) v *= power();
            else return good(v);
        }
    }
    bool percentLater() { return percent(); }              // 50 / 10% is 500
    bool strongSign() { const char c = peek(); return c == '*' || c == '/'; }   // 200 + 10% * 3: a tenth, three times
    long double expr() {
        const Deeper deeper(deep);
        long double v = term(nullptr);
        for (;;) {
            if (take('+')) v += term(&v);
            else if (take('-')) v -= term(&v);
            else return good(v);
        }
    }
};

struct Bits : Reader {
    int base;
    Bits(const std::string& text, int b) : Reader{text}, base(b) {}
    static int64_t wrap(uint64_t v) { return static_cast<int64_t>(v); }
    static uint64_t u(int64_t v) { return static_cast<uint64_t>(v); }

    int64_t number() {
        skip();
        int b = base;
        if (at + 1 < s.size() && s[at] == '0' && (s[at + 1] == 'x' || s[at + 1] == 'o' || (s[at + 1] == 'b' && base != 16))) {
            b = s[at + 1] == 'x' ? 16 : s[at + 1] == 'o' ? 8 : 2;
            at += 2;
            if (at >= s.size()) throw Unfinished();
        }
        uint64_t v = 0;
        size_t n = 0;
        for (; at < s.size(); ++at) {
            const char c = s[at];
            if (c == ',' && b == 10 && n) continue;
            const int d = digit(c) ? c - '0' : letter(c) ? (c | 32) - 'a' + 10 : 99;
            if (d >= b) { if (d < 36 && n) fail(std::string("“") + c + "” isn't a digit in base " + std::to_string(b)); break; }
            if (v > (b == 10 ? static_cast<uint64_t>(INT64_MAX) : UINT64_MAX) / static_cast<uint64_t>(b)) fail("That's more than 64 bits");
            v = v * static_cast<uint64_t>(b) + static_cast<uint64_t>(d);
            if (b == 10 && v > static_cast<uint64_t>(INT64_MAX)) fail("That's more than 64 bits");
            ++n;
        }
        if (!n) lost();
        return wrap(v);
    }
    int64_t unary() {
        const Deeper deeper(deep);
        if (take('-')) return wrap(0 - u(unary()));
        if (take('+')) return unary();
        if (take('~') || word("not")) return ~unary();
        if (take('(')) {
            const int64_t v = either();
            if (!take(')') && peek() != '\0') lost();
            return v;
        }
        return number();
    }
    int64_t product() {
        int64_t v = unary();
        for (;;) {
            if (take('*')) v = wrap(u(v) * u(unary()));
            else if (const char c = peek(); c == '/' || c == '%' || word("mod")) {
                if (c == '/' || c == '%') ++at;
                const int64_t d = unary();
                if (d == 0) fail("Nothing can be divided by 0");
                if (d == -1) v = c == '/' ? wrap(0 - u(v)) : 0;                // (the least one by −1 doesn't fit)
                else v = c == '/' ? v / d : v % d;
            } else return v;
        }
    }
    int64_t sum() {
        int64_t v = product();
        for (;;) {
            if (take('+')) v = wrap(u(v) + u(product()));
            else if (take('-')) v = wrap(u(v) - u(product()));
            else return v;
        }
    }
    int64_t shift() {
        int64_t v = sum();
        for (;;) {
            skip();
            const bool left = s.compare(at, 2, "<<") == 0;
            if (!left && s.compare(at, 2, ">>") != 0) return v;
            at += 2;
            const int64_t by = sum();
            if (by < 0 || by > 63) fail("A shift is by 0 to 63");
            v = left ? wrap(u(v) << by) : wrap(u(v) >> by);
        }
    }
    int64_t both() { int64_t v = shift(); while (take('&') || word("and")) v &= shift(); return v; }
    int64_t other() { int64_t v = both(); while (take('^') || word("xor")) v ^= both(); return v; }
    int64_t either() {
        const Deeper deeper(deep);
        int64_t v = other();
        while (take('|') || word("or")) v |= other();
        return v;
    }
};

}  // namespace

Answer evaluate(const std::string& text, const Options& how) {
    Answer a;
    if (text.size() > 4000) { a.error = "That's too long"; return a; }
    const std::string s = plain(text);
    Options o = how;
    o.last_shown = plain(how.last_shown);
    // One below zero starts with its sign, which isn't the number's: take it off both.
    if (o.last_shown.starts_with('-')) { o.last_shown.erase(0, 1); o.last = -o.last; }
    std::string t = s;
    const bool minus = o.last < 0 || (how.last_shown.size() && o.last_shown.size() != plain(how.last_shown).size());
    Sum r(t, o);
    try {
        if (minus && t.starts_with('-') && t.compare(1, o.last_shown.size(), o.last_shown) == 0) {
            // (the number is read at place 0, so give the rest from there)
            const size_t n = 1 + o.last_shown.size();
            if (n == t.size() || !(digit(t[n]) || t[n] == '.' || t[n] == ',' || t[n] == 'e' || t[n] == 'E')) {
                if (n == t.size()) { a.value = how.last; return a; }
                if (t[n] != '^' && t[n] != '!') {
                    char exact[64];
                    std::snprintf(exact, sizeof(exact), "%.21Lg", -how.last);
                    t = "-" + std::string(exact) + t.substr(n);
                }
            }
            o.last_shown.clear();
        }
        a.value = r.expr();
        if (r.peek() != '\0') r.lost();
        if (a.value == 0) a.value = 0;                     // (no −0)
    } catch (const Unfinished& e) { a.error = e.what(); a.unfinished = true;
    } catch (const std::exception& e) { a.error = e.what(); }
    return a;
}

std::string shown(long double v) {
    if (v == 0) return "0";
    char s[64];
    if (v == std::floor(v) && std::fabs(v) < 1e18L) std::snprintf(s, sizeof(s), "%.0Lf", v);
    else std::snprintf(s, sizeof(s), "%.15Lg", v);
    return s;
}

Whole evaluateWhole(const std::string& text, int base) {
    Whole w;
    if (text.size() > 4000) { w.error = "That's too long"; return w; }
    const std::string s = plain(text);
    Bits r(s, base);
    try {
        w.value = r.either();
        if (r.peek() != '\0') r.lost();
    } catch (const Unfinished& e) { w.error = e.what(); w.unfinished = true;
    } catch (const std::exception& e) { w.error = e.what(); }
    return w;
}

std::string inBase(int64_t v, int base) {
    if (base == 10) return std::to_string(v);
    std::string s;
    for (auto u = static_cast<uint64_t>(v); u || s.empty(); u /= static_cast<uint64_t>(base)) s.insert(s.begin(), "0123456789ABCDEF"[u % static_cast<uint64_t>(base)]);
    return s;
}

std::string grouped(const std::string& d, int every, char with) {
    const size_t from = d.starts_with('-') ? 1 : 0;
    std::string s = d.substr(0, from);
    for (size_t i = from; i < d.size(); ++i) {
        if (i > from && (d.size() - i) % static_cast<size_t>(every) == 0) s += with;
        s += d[i];
    }
    return s;
}

const std::vector<Kind>& kinds() {
    static const std::vector<Kind> k{
        {"Length", {{"Metres", "m", 1}, {"Centimetres", "cm", 0.01L}, {"Millimetres", "mm", 0.001L}, {"Kilometres", "km", 1000}, {"Inches", "in", 0.0254L}, {"Feet", "ft", 0.3048L},
                    {"Yards", "yd", 0.9144L}, {"Miles", "mi", 1609.344L}, {"Sea miles", "nmi", 1852}}},
        {"Weight", {{"Kilograms", "kg", 1}, {"Grams", "g", 0.001L}, {"Milligrams", "mg", 0.000001L}, {"Tonnes", "t", 1000}, {"Ounces", "oz", 0.028349523125L}, {"Pounds", "lb", 0.45359237L}, {"Stones", "st", 6.35029318L},
                    {"Geun (meat)", "근", 0.6L}, {"Don (gold)", "돈", 0.00375L}}},
        {"Temperature", {{"Celsius", "°C", 1, 273.15L}, {"Fahrenheit", "°F", 5.0L / 9, 459.67L * 5 / 9}, {"Kelvin", "K", 1}}},
        {"Area", {{"Square metres", "m²", 1}, {"Square centimetres", "cm²", 0.0001L}, {"Square kilometres", "km²", 1e6L}, {"Hectares", "ha", 10000}, {"Pyeong", "평", 400.0L / 121}, {"Square feet", "ft²", 0.09290304L}, {"Acres", "ac", 4046.8564224L}, {"Square miles", "mi²", 2589988.110336L}}},
        {"Volume", {{"Litres", "L", 1}, {"Millilitres", "mL", 0.001L}, {"Cubic metres", "m³", 1000}, {"Teaspoons (US)", "tsp", 0.00492892159375L}, {"Tablespoons (US)", "tbsp", 0.01478676478125L}, {"Cups (US)", "cup", 0.2365882365L},
                    {"Fluid ounces (US)", "fl oz", 0.0295735295625L}, {"Pints (UK)", "pt", 0.56826125L}, {"Gallons (US)", "gal", 3.785411784L}}},
        {"Speed", {{"Kilometres an hour", "km/h", 1 / 3.6L}, {"Metres a second", "m/s", 1}, {"Miles an hour", "mph", 0.44704L}, {"Knots", "kn", 1852.0L / 3600}, {"Feet a second", "ft/s", 0.3048L}}},
        {"Data", {{"Bytes", "B", 1}, {"Bits", "bit", 0.125L}, {"Kilobytes", "kB", 1e3L}, {"Megabytes", "MB", 1e6L}, {"Gigabytes", "GB", 1e9L}, {"Terabytes", "TB", 1e12L}, {"Kibibytes", "KiB", 1024}, {"Mebibytes", "MiB", 1048576}, {"Gibibytes", "GiB", 1073741824}, {"Tebibytes", "TiB", 1099511627776.0L}}}};
    return k;
}

long double convert(const Unit& from, const Unit& to, long double v) {
    if (&from == &to) return v;
    const long double r = (v * from.factor + from.plus - to.plus) / to.factor;
    return std::fabs(r) < 1e-15L && (from.plus != 0 || to.plus != 0) ? 0 : r;
}

}  // namespace maths
