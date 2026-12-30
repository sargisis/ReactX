// rx-charts in a terminal (testing::Screen) and its number text.
#include <algorithm>
#include <string>

#include "reactx/testing.hpp"
#include "rx/charts.hpp"

using namespace rx;

namespace {
int count(const std::string& text, const std::string& part) {
    int n = 0;
    for (auto at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
}
}  // namespace

RX_TEST(short_numbers) {
    CHECK(charts::shortNumber(0) == "0");
    CHECK(charts::shortNumber(12) == "12");
    CHECK(charts::shortNumber(1.5) == "1.5");
    CHECK(charts::shortNumber(-3.25) == "-3.25");
    CHECK(charts::shortNumber(0.004) == "0");
    CHECK(charts::shortNumber(9999) == "9999");
    CHECK(charts::shortNumber(12345) == "12.3k");
    CHECK(charts::shortNumber(4100000) == "4.1M");
    CHECK(charts::shortNumber(250.6) == "251");
}

RX_TEST(bars_are_as_long_as_their_values) {
    testing::Screen s(charts::bar({.labels = {"Mon", "Tue", "Wed"},
                                   .series = {{.name = "Steps", .values = {5000, 10000, 2500}}},
                                   .title = "Steps",
                                   .width = 40}),
                      60, 12);
    auto lines = s.lines();
    CHECK(s.shows("Steps"));
    CHECK(s.shows("Mon") && s.shows("10k") && s.shows("2500"));
    int mon = 0, tue = 0, wed = 0;
    for (const auto& l : lines) {
        if (l.starts_with("Mon")) mon = count(l, "█");
        if (l.starts_with("Tue")) tue = count(l, "█");
        if (l.starts_with("Wed")) wed = count(l, "█");
    }
    CHECK(tue > 0 && mon * 2 >= tue - 1 && mon * 2 <= tue + 1);  // half as long, give or take an eighth
    CHECK(wed * 4 >= tue - 4 && wed * 4 <= tue + 4);
    CHECK(tue <= 40);
}

RX_TEST(bars_with_two_series_have_a_legend) {
    testing::Screen s(charts::bar({.labels = {"Q1", "Q2"},
                                   .series = {{.name = "2025", .values = {3, 4}}, {.name = "2026", .values = {5, 6}}},
                                   .width = 40}),
                      60, 12);
    CHECK(s.shows("■ 2025") && s.shows("■ 2026"));
    CHECK(s.shows("Q1") && s.shows("Q2"));
}

RX_TEST(a_line_is_drawn_in_braille_with_its_scale) {
    testing::Screen s(charts::line({.labels = {"Jan", "Feb", "Mar", "Apr"},
                                    .series = {{.name = "Visits", .values = {10, 40, 25, 80}}},
                                    .unit = "k",
                                    .rows = 6,
                                    .width = 40}),
                      60, 14);
    std::string text = s.text();
    CHECK(text.find("\xE2\xA0") != std::string::npos || text.find("\xE2\xA1") != std::string::npos ||
          text.find("\xE2\xA2") != std::string::npos || text.find("\xE2\xA3") != std::string::npos);  // braille cells
    CHECK(s.shows("80k") && s.shows("0k"));  // the axis: 0 .. 80
    CHECK(s.shows("Jan") && s.shows("Apr"));
}

RX_TEST(pie_shows_shares) {
    testing::Screen s(charts::pie({.labels = {"Rent", "Food", "Fun"}, .values = {50, 30, 20}, .title = "Budget", .width = 40}),
                      60, 10);
    CHECK(s.shows("Budget"));
    CHECK(s.shows("50%") && s.shows("30%") && s.shows("20%"));
    CHECK(count(s.text(), "█") == 40);  // the split bar fills its width
}

RX_TEST(empty_charts_draw_nothing_bad) {
    testing::Screen a(charts::bar({.width = 30}), 40, 6);
    testing::Screen b(charts::line({.width = 30}), 40, 14);
    testing::Screen c(charts::pie({.labels = {"x"}, .values = {0}, .width = 30}), 40, 6);
    CHECK(c.shows("0%"));
}

RX_TEST(width_follows_the_window) {
    testing::Screen s(charts::bar({.labels = {"A"}, .series = {{.values = {1}}}}), 30, 4);
    for (const auto& l : s.lines()) CHECK(count(l, "█") <= 26);
}

namespace {
int cells(const std::string& line) {
    int n = 0;
    for (char c : line) n += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
    return n;
}
Element framed(Element child) {  // like a ui::card: a border and a space on each side
    return h("box", {{"border", true}, {"paddingX", 1}}, {std::move(child)});
}
}  // namespace

RX_TEST(bars_fit_a_box_in_a_box) {
    testing::Screen s(framed(framed(charts::bar({.labels = {"Open", "Monitoring"},
                                                 .series = {{.values = {4, 2}}},
                                                 .unit = " incidents"}))),
                      80, 8);
    CHECK(s.shows("4 incidents"));  // was cut by the border: the bars took the window's width
    CHECK(s.shows("2 incidents"));
    int open = 0, monitoring = 0;
    for (const auto& l : s.lines()) {
        CHECK(cells(l) <= 80);
        if (l.contains("Open")) open = count(l, "█");
        if (l.contains("Monitoring")) monitoring = count(l, "█");
    }
    CHECK(open > 40);  // the bars still use the room there is
    CHECK(monitoring * 2 >= open - 1 && monitoring * 2 <= open + 1);
}

RX_TEST(pie_fills_its_box) {
    testing::Screen s(h("box", {{"width", 40}, {"border", true}},
                        {charts::pie({.labels = {"a", "b", "c"}, .values = {1, 1, 2}})}),
                      60, 10);
    CHECK(count(s.text(), "█") == 38);  // the box's inside, split between the slices
    CHECK(s.shows("50%"));
}

namespace {
// Braille and the axis: how far right the drawing of a line chart goes, and
// whether every row ends inside the frame (the right border is still there).
int brailleCells(const std::string& line) {
    int n = 0;
    for (std::size_t i = 0; i + 2 < line.size(); ++i)
        n += line[i] == '\xE2' && static_cast<unsigned char>(line[i + 1]) >= 0xA0 && static_cast<unsigned char>(line[i + 1]) <= 0xA3;
    return n;
}
int widestLine(const testing::Screen& s) {  // a flat line has a braille cell in every column of the plot
    int widest = 0;
    for (const auto& l : s.lines()) widest = std::max(widest, brailleCells(l));
    return widest;
}
charts::LineChartProps flat(int width = 0) {  // the axis: "1", "0.5", "0" (3 cells), a space, the bar
    return {.labels = {"Jan", "Dec"}, .series = {{.values = {1, 1}}, {.values = {0, 1}}}, .rows = 4, .width = width};
}
}  // namespace

RX_TEST(a_line_fits_its_box) {
    testing::Screen s(h("box", {{"width", 40}, {"border", true}}, {charts::line(flat())}), 100, 12);
    CHECK(widestLine(s) == 38 - 5);  // the inside of the box without the axis; was cut: drawn for the window
    CHECK(s.shows("Jan") && s.shows("Dec"));  // the last label was outside the box
}

RX_TEST(a_line_fits_a_box_in_a_box) {
    testing::Screen s(framed(framed(charts::line(flat()))), 80, 14);
    CHECK(widestLine(s) == 80 - 8 - 5);
    CHECK(s.shows("Dec"));
}

RX_TEST(lines_share_a_row) {
    testing::Screen s(h("box", {{"direction", "row"}}, {charts::line(flat()), charts::line(flat())}), 80, 12);
    CHECK(widestLine(s) == 80 - 2 * 5);
    std::string text = s.text();
    CHECK(count(text, "Dec") == 2);
}

RX_TEST(a_line_follows_the_window) {
    testing::Screen s(charts::line(flat()), 60, 12);
    CHECK(widestLine(s) == 60 - 5);
    s.resize(90, 12);
    CHECK(widestLine(s) == 90 - 5);
    s.resize(40, 12);
    CHECK(widestLine(s) == 40 - 5);
}

namespace {
Element Sidebar(const Props&) {  // its state changes the chart's room; the chart itself isn't rendered again
    auto [open, setOpen] = useState(false);
    return h("box", {{"width", open ? 30 : 10}, {"flexShrink", 0}},
             {h("button", {{"onClick", [open, setOpen] { setOpen(!open); }}}, {"side"})});
}
}  // namespace

RX_TEST(a_line_follows_its_box) {
    testing::Screen s(h("box", {{"direction", "row"}}, {h(Sidebar), charts::line(flat())}), 80, 12);
    CHECK(widestLine(s) == 80 - 10 - 5);
    CHECK(s.click("side"));
    CHECK(widestLine(s) == 80 - 30 - 5);
    CHECK(s.shows("Dec"));
    CHECK(s.click("side"));
    CHECK(widestLine(s) == 80 - 10 - 5);
}

RX_TEST(a_line_fills_a_centered_column) {
    testing::Screen s(h("box", {{"alignItems", "center"}}, {charts::line(flat())}), 60, 12);
    CHECK(widestLine(s) == 60 - 5);
}

RX_TEST(a_given_width_is_kept) {
    for (int width : {24, 40, 70}) {  // whatever the box and the window are
        testing::Screen narrow(h("box", {{"width", 80}}, {charts::line(flat(width))}), 100, 12);
        testing::Screen wide(charts::line(flat(width)), 200, 12);
        CHECK(widestLine(narrow) == width - 5);
        CHECK(widestLine(wide) == width - 5);
    }
}
