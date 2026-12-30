// rx::charts in the browser: what a screen reader gets (aria-label of the SVG).
// WebAssembly under Node with tests/web/fake_dom.js.
#include <emscripten.h>

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "reactx/dom.hpp"
#include "reactx/reactx.hpp"
#include "rx/charts.hpp"

using namespace rx;

namespace {

int failures = 0;

#define CHECK(cond)                                                                   \
    do {                                                                              \
        if (!(cond)) {                                                                \
            ++failures;                                                               \
            std::cerr << "  FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; \
        }                                                                             \
    } while (0)

std::string html() { return emscripten_run_script_string("rxTest.html()"); }

// A chart is one image with exactly this name.
bool hasLabel(const std::string& label) { return html().find("aria-label=\"" + label + "\"") != std::string::npos; }

Element App(const Props&) {
    return h("div", {}, {
        charts::bar({.labels = {"Mon", "Tue"}, .series = {{.name = "Steps", .values = {6200, 8100}}}, .title = "Week", .unit = " st"}),
        charts::line({.labels = {"Jan", "Feb"},
                      .series = {{.name = "Visits", .values = {10, NAN}}, {.values = {3, 4}}},
                      .title = "Traffic"}),
        charts::pie({.labels = {"Rent", "Food"}, .values = {750, 250}, .title = "Budget", .unit = " $"}),
        charts::bar({.series = {{.values = std::vector<double>(30, 1)}}}),
        charts::line({.title = "Empty"}),
        charts::pie({}),
        charts::bar({.series = {{.values = {1}}}, .title = "A", .ariaLabel = "Own bar text"}),
        charts::line({.series = {{.values = {1}}}, .title = "B", .ariaLabel = "Own line text"}),
        charts::pie({.values = {1}, .title = "C", .ariaLabel = "Own pie text"}),
    });
}

}  // namespace

int main() {
    mountDom(h(App));
    CHECK(html().find("role=\"img\"") != std::string::npos);

    CHECK(hasLabel("Bar chart: Week. Steps: Mon 6200 st, Tue 8100 st"));
    // A gap is said in words; a series without a name is called what the legend calls it.
    CHECK(hasLabel("Line chart: Traffic. Visits: Jan 10, Feb no data. Series 2: Jan 3, Feb 4"));
    CHECK(hasLabel("Pie chart: Budget. Rent 750 $ (75%), Food 250 $ (25%)"));
    CHECK(html().find("aria-label=\"Bar chart. 1 1, 2 1, ") != std::string::npos);  // no title, one unnamed series
    CHECK(html().find("24 1, and 6 more\"") != std::string::npos);                  // cut, and says so
    CHECK(hasLabel("Line chart: Empty. No data"));
    CHECK(hasLabel("Pie chart. No data"));

    // The app's own text replaces the default one.
    CHECK(hasLabel("Own bar text") && hasLabel("Own line text") && hasLabel("Own pie text"));

    std::cout << (failures ? "FAILED: " + std::to_string(failures) : std::string("OK, all tests passed")) << '\n';
    return failures ? 1 : 0;
}
