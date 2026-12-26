// Calculator — sums, functions, whole numbers as programs have them, and units.
// What's worked out is in maths.h; this is the window.

#include "maths.h"
#include "shared/protocol.h"
#include "xkit/app_settings.h"
#include "xkit/application.h"
#include "xkit/translator.h"
#include "xkit/clipboard.h"
#include "xkit/element.h"
#include "xkit/widget.h"
#include "xkit/xbus_client.h"
#include "shared/icons.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace fbx::xkit;
using namespace fbx::shared;

namespace {

using Widgets = std::vector<std::shared_ptr<Widget>>;
// Digits raised, signs a shade apart (the theme's hover, over the window: lighter in dark,
// darker in light; its pressed was too heavy in light), functions on the card, = the
// accent; Clear says so in red.
constexpr ThemeRole kText = ThemeRole::Text, kDim = ThemeRole::TextSecondary, kKey = ThemeRole::SurfaceRaised, kSign = ThemeRole::Hover,
                    kFunction = ThemeRole::Surface, kEquals = ThemeRole::AccentFill, kClear = ThemeRole::SurfaceRaised, kBack = ThemeRole::Background,
                    kCard = ThemeRole::Surface;
constexpr size_t kKept = 40;                               // sums remembered

enum Mode { kBasic, kScientific, kProgrammer, kUnits };

class Calculator {
public:
    std::shared_ptr<Widget> build() {
        modes_ = std::make_shared<SegmentedControlWidget>(std::vector<std::string>{fbx::xkit::tr("Basic"), fbx::xkit::tr("Scientific"), fbx::xkit::tr("Programmer"), fbx::xkit::tr("Units")}, 0, [this](int m) {
            mode_ = m;
            AppSettings::save("mode", std::to_string(m));
            show();
        }, 104.0f);
        input_ = std::make_shared<TextInputWidget>("");
        input_->setPlaceholder(fbx::xkit::tr("Type a sum, or use the keys"));
        input_->setAccessibilityLabel(fbx::xkit::tr("The sum"));
        input_->setFontSize(textSize(TextRole::Title));
        input_->setOnChanged([this](const std::string& s) {
            // A digit typed right after a result begins another sum, as with the keys.
            const bool another = std::exchange(answered_, false) && s.size() == last_shown_.size() + 1 && s.starts_with(last_shown_) && s.back() >= '0' && s.back() <= '9';
            if (another) input_->setText(s.substr(s.size() - 1));
            preview();
        });
        input_->setOnSubmit([this](const std::string&) { equals(); });
        input_->setAutofocus(true);
        field(input_);
        result_ = label("0", textSize(TextRole::Display), kText, 300);
        note_ = label("", textSize(TextRole::Body), kDim);
        auto top = std::make_shared<FlexColumn>(Widgets{});
        top->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        top->setGap(10);
        top->setPadding(12);
        top->setBackgroundColor(kCard);
        display_ = top;

        keys_ = std::make_shared<FlexColumn>();
        keys_->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        keys_->setPadding(10);
        keys_->setGap(6);
        keys_->setFlexGrow(1.0f);
        left_ = std::make_shared<FlexColumn>(Widgets{top, keys_});
        left_->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        left_->setFlexGrow(1.0f);

        past_ = std::make_shared<FlexColumn>();
        past_->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        past_->setPadding(10);
        past_->setGap(4);
        past_scroll_ = std::make_shared<ScrollViewWidget>(past_);
        past_scroll_->setFixedSize(230.0f * textScale(), 0);
        root_ = std::make_shared<FlexRow>(Widgets{});
        root_->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        root_->setFlexGrow(1.0f);
        auto bar = line({modes_, std::make_shared<Spacer>(1, 1, true)});
        bar->setPadding(12);
        bar->setBackgroundColor(kCard);
        auto whole = std::make_shared<FlexColumn>(Widgets{bar, root_});
        whole->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        whole->setBackgroundColor(kBack);

        amount_ = std::make_shared<TextInputWidget>("1");
        amount_->setAccessibilityLabel(fbx::xkit::tr("How much"));
        amount_->setFontSize(textSize(TextRole::Title));
        field(amount_);
        amount_->setOnChanged([this](const std::string&) { XApplication::post([this] { units(); }); });
        amount_->setOnSubmit([this](const std::string&) { XApplication::post([this] { units(); }); });
        show();
        fillPast();
        return whole;
    }

    void start() {
        XApplication::setTitle(fbx::xkit::tr("Calculator"));
        AppSettings::load("mode", [this](const std::string& v) {
            const int m = std::atoi(v.c_str());
            if (m < kBasic || m > kUnits) return;
            mode_ = m;
            modes_->setSelected(m);
            show();
        });
        AppSettings::load("angle", [this](const std::string& v) { degrees_ = v != "rad"; show(); });
        AppSettings::load("base", [this](const std::string& v) {
            const int b = std::atoi(v.c_str());
            if (b == 2 || b == 8 || b == 10 || b == 16) { base_ = b; show(); }
        });
        AppSettings::load("units", [this](const std::string& v) {
            int k = 0, a = 0, b = 0;
            const auto& all = maths::kinds();
            if (std::sscanf(v.c_str(), "%d %d %d", &k, &a, &b) != 3 || k < 0 || k >= static_cast<int>(all.size())) return;
            const int n = static_cast<int>(all[static_cast<size_t>(k)].units.size());
            if (a < 0 || b < 0 || a >= n || b >= n) return;
            kind_ = k, from_ = a, to_ = b;
            show();
        });
        for (size_t i = 0; i < kKept; ++i)                  // "<which>|2+2 = 4", each in a place that comes round again
            AppSettings::load("sum" + std::to_string(i), [this](const std::string& v) {
                char* end = nullptr;
                const long n = std::strtol(v.c_str(), &end, 10);
                if (n <= 0 || *end != '|' || std::string(end).find(" = ") == std::string::npos) return;
                past_sums_[n] = end + 1;
                XApplication::post([this] { fillPast(); });
            });
    }

    // Esc empties the sum.
    bool key(const InputMessage& e) {
        if (e.type_ != InputEventType::KeyPress || e.value_b_ == 0 || e.value_a_ != 1 || mode_ == kUnits || input_->text().empty()) return false;
        clear();
        return true;
    }

private:
    static std::shared_ptr<TextWidget> label(const std::string& s, float size, ThemeRole c, uint32_t weight = 400) {
        auto t = std::make_shared<TextWidget>(fbx::xkit::tr(s), size);   // (in the desktop's language: a number stays as it is)
        t->setColor(c);
        t->setFontWeight(weight);
        return t;
    }
    static std::shared_ptr<ButtonWidget> key(const std::string& cap, std::function<void()> f, ThemeRole back = kKey, float size = textSize(TextRole::Subtitle)) {
        auto b = std::make_shared<ButtonWidget>(label(cap, size, back == kEquals ? ThemeRole::OnAccent : kText), std::move(f));
        b->setBackgroundColor(back);
        b->setBorderRadius(radius::control);
        b->setPadding(0);
        b->setFlexGrow(1.0f);
        b->setFlexBasis(0);
        // What a screen reader says for one whose caption is a sign.
        static const std::map<std::string, const char*> kSpoken{
            {"+", "plus"}, {"−", "minus"}, {"×", "times"}, {"÷", "divided by"}, {"=", "equals"}, {".", "point"}, {"%", "percent"}, {"(", "open bracket"}, {")", "close bracket"},
            {"xⁿ", "to the power of"}, {"±", "plus or minus"}, {"√", "square root"}, {ICON_BACKSPACE, "delete"}, {"π", "pi"}, {"x²", "squared"}, {"n!", "factorial"}, {"C", "clear"}, {"<<", "shift left"}, {">>", "shift right"}};
        if (const auto it = kSpoken.find(cap); it != kSpoken.end()) b->setAccessibilityLabel(fbx::xkit::tr(it->second));
        return b;
    }
    // As wide as its caption, beside other things.
    static void small(const std::shared_ptr<ButtonWidget>& b) {
        b->setFlexGrow(0);
        b->setFlexBasis(-1);
        b->setPadding(9);
    }
    static void field(const std::shared_ptr<TextInputWidget>& f) {
        f->setPadding(8);
        f->setBackgroundColor(ThemeRole::Background);
        f->setBorderRadius(radius::control);
    }
    void row(Widgets in) {
        auto r = std::make_shared<FlexRow>(std::move(in));
        r->setGap(6);
        r->setFlexGrow(1.0f);
        r->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        keys_->addChild(r);
    }
    std::shared_ptr<ButtonWidget> types(const std::string& cap, const std::string& what, ThemeRole back = kKey) { return key(cap, [this, what] { add(what); }, back, cap.size() > 4 ? textSize(TextRole::Body) : textSize(TextRole::Subtitle)); }
    std::shared_ptr<ButtonWidget> types(const std::string& cap, ThemeRole back = kKey) { return types(cap, cap, back); }
    // Words the catalog has in another sense (sound's Volume, a date's From).
    static std::string unitWord(const std::string& w) {
        if (fbx::xkit::korean()) {
            static const std::map<std::string, std::string> kHere{{"Volume", "부피"}, {"Area", "넓이"}, {"From", "변환 전"}, {"To", "변환 후"}};
            if (const auto it = kHere.find(w); it != kHere.end()) return it->second;
        }
        return fbx::xkit::tr(w);
    }
    // What maths says, in the desktop's language (maths stays English for its tests).
    static std::string errorShown(const std::string& e) {
        static const std::string known = "” isn't known here", base = "” isn't a digit in base ";
        if (e.starts_with("“") && e.ends_with(known)) return fbx::xkit::trf("“{0}” isn't known here", {e.substr(3, e.size() - 3 - known.size())});
        if (const size_t at = e.find(base); e.starts_with("“") && at != std::string::npos) return fbx::xkit::trf("“{0}” isn't a digit in base {1}", {e.substr(3, at - 3), e.substr(at + base.size())});
        return fbx::xkit::tr(e);
    }
    void note(const std::string& s) { note_->setText(errorShown(s)); XApplication::requestFrame(); }

    // ── The sum ──────────────────────────────────────────────────────────────

    void add(const std::string& what) {
        std::string s = input_->text();
        // A power of a result below zero is of all of it: (−4)².
        if (answered_ && s.starts_with('-') && (what.starts_with('^') || what == "!")) s = "(" + s + ")";
        // A digit after a result begins another sum.
        if (answered_ && !what.empty() && ((what[0] >= '0' && what[0] <= '9') || what == ".")) s.clear();
        answered_ = false;
        input_->setText(s + what);
        preview();
    }
    void back() {
        std::string s = input_->text();
        while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back();
        if (!s.empty()) s.pop_back();
        answered_ = false;
        input_->setText(s);
        preview();
    }
    void clear() {
        input_->setText("");
        answered_ = false;
        result_->setText("0");
        note("");
        if (mode_ == kProgrammer) bases(0);
    }
    void turn() {
        std::string s = input_->text();
        if (s.starts_with('-')) s.erase(0, 1);
        else s.insert(0, "-");
        input_->setText(s);
        preview();
    }

    struct Result { std::string shown, error; bool unfinished = false; long double value = 0; int64_t whole = 0; };
    Result workOut() const {
        if (mode_ == kProgrammer) {
            const auto w = maths::evaluateWhole(input_->text(), base_);
            return {maths::inBase(w.value, base_), w.error, w.unfinished, 0, w.value};
        }
        const auto a = maths::evaluate(input_->text(), {degrees_, last_shown_, last_});
        return {maths::shown(a.value), a.error, a.unfinished, a.value, 0};
    }
    // While typing: the answer so far. What isn't a sum yet leaves the one before.
    void preview() {
        if (input_->text().empty()) { result_->setText("0"); note(""); if (mode_ == kProgrammer) bases(0); return; }
        const Result r = workOut();
        if (r.error.empty()) { result_->setText(r.shown); if (mode_ == kProgrammer) bases(r.whole); }
        note(r.error.empty() || r.unfinished ? "" : r.error);
    }
    void equals() {
        const std::string sum = input_->text();
        if (sum.find_first_not_of(' ') == std::string::npos) return;
        const Result r = workOut();
        if (!r.error.empty()) { note(r.error); return; }
        result_->setText(r.shown);
        note("");
        if (sum != r.shown) keep(sum + " = " + r.shown);
        last_shown_ = r.shown;
        last_ = r.value;
        input_->setText(r.shown);
        answered_ = true;
        if (mode_ == kProgrammer) bases(r.whole);
    }
    [[nodiscard]] std::string copied() const { return mode_ == kUnits ? converted_ : result_->text(); }

    // ── What was worked out before ───────────────────────────────────────────

    void keep(const std::string& line) {
        const long n = past_sums_.empty() ? 1 : past_sums_.rbegin()->first + 1;
        past_sums_[n] = line;
        while (past_sums_.size() > kKept) past_sums_.erase(past_sums_.begin());
        if (line.size() <= 200) AppSettings::save("sum" + std::to_string(static_cast<size_t>(n) % kKept), std::to_string(n) + "|" + line);
        fillPast();
    }
    void fillPast() {
        past_->clearChildren();
        auto head = std::make_shared<FlexRow>(Widgets{label("History", textSize(TextRole::Body), kDim, 600), std::make_shared<Spacer>(1, 1, true)});
        head->setCrossAxisAlignment(CrossAxisAlignment::Center);
        head->setPadding(4);
        if (!past_sums_.empty()) {
            auto none = std::make_shared<ButtonWidget>(label("Clear", textSize(TextRole::Body), kDim), [this] {
                XApplication::post([this] {
                    for (const auto& [n, line] : past_sums_) AppSettings::save("sum" + std::to_string(static_cast<size_t>(n) % kKept), "");
                    past_sums_.clear();
                    fillPast();
                });
            });
            none->setAccessibilityLabel(fbx::xkit::tr("Clear the history"));
            none->setPadding(6);
            none->setBackgroundColor(kKey);
            none->setBorderRadius(radius::control);
            head->addChild(none);
        }
        past_->addChild(head);
        if (past_sums_.empty()) past_->addChild(label("What you work out is kept here.", textSize(TextRole::Body), kDim));
        for (auto it = past_sums_.rbegin(); it != past_sums_.rend(); ++it) {
            const std::string& line = it->second;
            auto b = std::make_shared<ButtonWidget>(line_of(line), [this, sum = line.substr(0, line.rfind(" = "))] {
                if (mode_ == kUnits) return;
                answered_ = false;
                input_->setText(sum);
                preview();
            });
            b->setPadding(8);
            b->setBackgroundColor(kCard);
            b->setBorderRadius(radius::control);
            past_->addChild(b);
        }
        XApplication::requestFrame();
    }

    // ── The keys ─────────────────────────────────────────────────────────────

    void show() {
        keys_->clearChildren();
        display_->clearChildren();
        if (mode_ != kUnits) {
            display_->addChild(input_);
            display_->addChild(answerRow());
        }
        display_->setPadding(mode_ == kUnits ? 0.0f : 12.0f);
        root_->clearChildren();
        root_->addChild(left_);
        if (mode_ != kUnits) root_->addChild(past_scroll_);
        if (mode_ == kUnits) units();
        else if (mode_ == kProgrammer) programmer();
        else numbers();
        if (mode_ != kUnits) preview();
        XApplication::requestFrame();
    }
    std::shared_ptr<Widget> answerRow() {
        auto copy = key("Copy", [this] { Clipboard::setString(*XApplication::getBus(), copied()); note("Copied"); }, kSign, textSize(TextRole::Body));
        small(copy);
        copy->setAccessibilityLabel(fbx::xkit::tr("Copy the result"));
        auto r = std::make_shared<FlexRow>(Widgets{result_, std::make_shared<Spacer>(1, 1, true), note_, copy});
        r->setCrossAxisAlignment(CrossAxisAlignment::Center);
        r->setGap(10);
        return r;
    }
    void numbers() {
        const bool more = mode_ == kScientific;
        if (more) {
            row({types("sin", "sin(", kFunction), types("cos", "cos(", kFunction), types("tan", "tan(", kFunction), types("ln", "ln(", kFunction), types("log", "log(", kFunction),
                 key(degrees_ ? "Degrees" : "Radians", [this] {
                     XApplication::post([this] { degrees_ = !degrees_; AppSettings::save("angle", degrees_ ? "deg" : "rad"); show(); });
                 }, kSign, textSize(TextRole::Body))});
            row({types("asin", "asin(", kFunction), types("acos", "acos(", kFunction), types("atan", "atan(", kFunction), types("exp", "exp(", kFunction), types("n!", "!", kFunction), types("mod", " mod ", kSign)});
            row({types("π", kFunction), types("e", kFunction), types("√", "√(", kFunction), types("x²", "^2", kFunction), types("xⁿ", "^", kFunction), types("1/x", "^-1", kFunction)});
        }
        auto clear_key = key("C", [this] { clear(); }, kClear);
        std::static_pointer_cast<TextWidget>(clear_key->child())->setColor(ThemeRole::Danger);
        auto back_key = key(ICON_BACKSPACE, [this] { back(); }, kSign);
        row({clear_key, types("(", kSign), types(")", kSign), types("%", kSign), back_key});
        row({types("7"), types("8"), types("9"), types("÷", "/", kSign), more ? types("^", kSign) : types("√", "√(", kSign)});
        row({types("4"), types("5"), types("6"), types("×", "*", kSign), types("x²", "^2", kSign)});
        row({types("1"), types("2"), types("3"), types("−", "-", kSign), key("±", [this] { turn(); }, kSign)});
        auto zero = types("0");
        zero->setFlexGrow(2.0f);
        zero->setFlexBasis(6);
        row({zero, types("."), types("+", kSign), key("=", [this] { equals(); }, kEquals, textSize(TextRole::Title))});
    }

    void programmer() {
        auto list = std::make_shared<FlexColumn>();
        list->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        list->setGap(3);
        base_rows_.clear();
        for (const auto& [name, base] : {std::pair{"Hexadecimal", 16}, std::pair{"Decimal", 10}, std::pair{"Octal", 8}, std::pair{"Binary", 2}}) {
            auto value = label("0", textSize(TextRole::Body), kText);
            value->setFontFamily("monospace");
            base_rows_[base] = value;
            auto n = std::make_shared<FlexRow>(Widgets{label(name, textSize(TextRole::Body), kDim)});
            n->setFixedSize(92.0f * textScale(), 0);
            auto in = std::make_shared<FlexRow>(Widgets{n, value, std::make_shared<Spacer>(1, 1, true)});
            auto b = std::make_shared<ButtonWidget>(in, [this, base = base] {
                XApplication::post([this, base] {               // the sum goes on in that one
                    const auto w = maths::evaluateWhole(input_->text(), base_);
                    if (w.error.empty() && !input_->text().empty()) input_->setText(maths::inBase(w.value, base));
                    base_ = base;
                    answered_ = false;
                    AppSettings::save("base", std::to_string(base));
                    show();
                });
            });
            b->setPadding(6);
            b->setBorderRadius(radius::control);
            b->setBackgroundColor(base == base_ ? ThemeRole::AccentSubtle : kCard);
            b->setAccessibilityLabel(base == base_ ? fbx::xkit::trf("{0}, typed in", {fbx::xkit::tr(name)}) : fbx::xkit::tr(name));
            list->addChild(b);
        }
        keys_->addChild(list);
        // Keys that aren't digits in this base are dim and do nothing.
        auto d = [this](const std::string& c) {
            const int v = c[0] <= '9' ? c[0] - '0' : c[0] - 'A' + 10;
            if (v < base_) return types(c);
            auto b = key(c, [] {}, kBack);
            std::static_pointer_cast<TextWidget>(b->child())->setColor(withAlpha(ThemeManager::getInstance().colorOf(ThemeRole::TextSecondary), 0.4f));
            return b;
        };
        row({types("and", " and ", kFunction), types("or", " or ", kFunction), types("xor", " xor ", kFunction), types("not", " not ", kFunction), types("<<", " << ", kFunction), types(">>", " >> ", kFunction)});
        row({d("A"), d("B"), d("7"), d("8"), d("9"), types("÷", "/", kSign)});
        row({d("C"), d("D"), d("4"), d("5"), d("6"), types("×", "*", kSign)});
        row({d("E"), d("F"), d("1"), d("2"), d("3"), types("−", "-", kSign)});
        auto clear_key = key("Clear", [this] { clear(); }, kClear, textSize(TextRole::Body));
        std::static_pointer_cast<TextWidget>(clear_key->child())->setColor(ThemeRole::Danger);
        auto back_key = key(ICON_BACKSPACE, [this] { back(); }, kSign);
        row({clear_key, back_key, types("%", kSign), d("0"), types("+", kSign), key("=", [this] { equals(); }, kEquals, textSize(TextRole::Title))});
    }
    void bases(int64_t v) {
        for (const auto& [base, w] : base_rows_) {
            const std::string s = maths::inBase(v, base);
            w->setText(base == 2 ? maths::grouped(s, 8, ' ') : base == 16 ? maths::grouped(s, 4, ' ') : base == 10 ? maths::grouped(s, 3, ',') : s);
        }
        XApplication::requestFrame();
    }

    // ── Units ────────────────────────────────────────────────────────────────

    static std::string pretty(long double v) {
        char s[48];
        std::snprintf(s, sizeof(s), "%.10Lg", v);
        return s;
    }
    void units() {
        if (mode_ != kUnits) return;
        const auto& all = maths::kinds();
        const auto& k = all[static_cast<size_t>(kind_)];
        const auto a = maths::evaluate(amount_->text());        // (a sum will do too: 3*12)
        const bool good = a.error.empty();
        const auto& from = k.units[static_cast<size_t>(from_)];
        const auto& to = k.units[static_cast<size_t>(to_)];
        converted_ = good ? pretty(maths::convert(from, to, a.value)) : "";
        if (!kinds_row_ || built_ != std::tuple(kind_, from_, to_)) {
            built_ = {kind_, from_, to_};
            auto save = [this] { AppSettings::save("units", std::to_string(kind_) + " " + std::to_string(from_) + " " + std::to_string(to_)); show(); };
            std::vector<std::string> names, choices;
            for (const auto& x : all) names.push_back(unitWord(x.name));
            for (const auto& u : k.units) choices.push_back(fbx::xkit::tr(u.name) + " (" + u.symbol + ")");
            auto pick = [&](const std::vector<std::string>& of, int at, const char* says, std::function<void(int)> f) {
                auto d = std::make_shared<DropdownWidget>(of, at, [f, save](int i) { XApplication::post([f, save, i] { f(i); save(); }); });
                d->setAccessibilityLabel(fbx::xkit::tr(says));
                d->setFixedSize(250.0f * textScale(), 0);
                return d;
            };
            kinds_row_ = line({label("What", textSize(TextRole::Body), kDim), pick(names, kind_, "What to convert", [this](int i) { if (i != kind_) { kind_ = i; from_ = 0; to_ = 1; } })});
            amount_->setFixedSize(200.0f * textScale(), 0);
            from_row_ = line({label(unitWord("From"), textSize(TextRole::Body), kDim), amount_, pick(k.units.size() ? choices : names, from_, "From which unit", [this](int i) { if (i == to_) to_ = from_; from_ = i; })});
            auto swap = key("Swap", [this, save] { XApplication::post([this, save] { std::swap(from_, to_); save(); }); }, kSign, textSize(TextRole::Body));
            auto copy = key("Copy", [this] { Clipboard::setString(*XApplication::getBus(), converted_); }, kSign, textSize(TextRole::Body));
            for (const auto& b : {swap, copy}) small(b);
            copy->setAccessibilityLabel(fbx::xkit::tr("Copy the result"));
            converted_text_ = label("", textSize(TextRole::LargeTitle), kText, 600);
            auto cell = line({converted_text_});
            cell->setFixedSize(200.0f * textScale(), 0);
            to_row_ = line({label(unitWord("To"), textSize(TextRole::Body), kDim), cell, pick(choices, to_, "To which unit", [this](int i) { if (i == from_) from_ = to_; to_ = i; }), swap, copy});
            for (const auto& r : {kinds_row_, from_row_, to_row_}) {     // (the words at the left take the same room)
                auto w = std::make_shared<FlexRow>(Widgets{r->children()[0]});
                w->setFixedSize(52.0f * textScale(), 0);
                Widgets in{w};
                for (size_t i = 1; i < r->children().size(); ++i) in.push_back(r->children()[i]);
                r->clearChildren();
                for (auto& x : in) r->addChild(x);
            }
        }
        converted_text_->setText(good ? converted_ : "—");
        auto others = std::make_shared<FlexColumn>();
        others->setCrossAxisAlignment(CrossAxisAlignment::Stretch);
        others->setGap(3);
        if (good)
            for (size_t i = 0; i < k.units.size(); ++i) {
                if (static_cast<int>(i) == from_ || static_cast<int>(i) == to_) continue;
                auto v = label(pretty(maths::convert(from, k.units[i], a.value)) + " " + k.units[i].symbol, textSize(TextRole::Subtitle), kText);
                auto r = line({label(k.units[i].name, textSize(TextRole::Body), kDim), std::make_shared<Spacer>(1, 1, true), v});
                r->setPadding(9);
                r->setBackgroundColor(kCard);
                r->setBorderRadius(radius::control);
                others->addChild(r);
            }
        auto scroll = std::make_shared<ScrollViewWidget>(others);
        scroll->setFlexGrow(1.0f);
        keys_->clearChildren();
        for (const auto& r : {kinds_row_, from_row_, to_row_}) keys_->addChild(r);
        keys_->addChild(label(good ? "The same in" : a.unfinished ? "How much?" : errorShown(a.error), textSize(TextRole::Body), kDim));
        keys_->addChild(scroll);
        XApplication::requestFrame();
    }
    // Starts at the left; a long one goes on under the edge.
    static std::shared_ptr<Widget> line_of(const std::string& s) { return line({label(s, textSize(TextRole::Body), kText), std::make_shared<Spacer>(1, 1, true)}); }
    static std::shared_ptr<FlexRow> line(Widgets in) {
        auto r = std::make_shared<FlexRow>(std::move(in));
        r->setGap(10);
        r->setCrossAxisAlignment(CrossAxisAlignment::Center);
        return r;
    }

    int mode_ = kBasic, base_ = 10, kind_ = 0, from_ = 0, to_ = 4;
    bool degrees_ = true, answered_ = false;                // answered_: what's in the field is a result
    std::string last_shown_, converted_;
    long double last_ = 0;
    std::map<long, std::string> past_sums_;
    std::map<int, std::shared_ptr<TextWidget>> base_rows_;
    std::tuple<int, int, int> built_{-1, -1, -1};
    std::shared_ptr<SegmentedControlWidget> modes_;
    std::shared_ptr<TextInputWidget> input_, amount_;
    std::shared_ptr<TextWidget> result_, note_, converted_text_;
    std::shared_ptr<FlexColumn> left_, display_, keys_, past_;
    std::shared_ptr<FlexRow> root_, kinds_row_, from_row_, to_row_;
    std::shared_ptr<ScrollViewWidget> past_scroll_;
};

}  // namespace

int main() {
    Calculator app;
    const auto root = app.build();
    return XApplication::Run(root, "/tmp/freebsdx.sock", false, false, [&app](XBusClient&) {
        XApplication::setOnShortcut([&app](const InputMessage& e) { return app.key(e); });
        app.start();
    });
}
