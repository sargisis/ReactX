// rx::charts in the browser: the SVG is drawn at the width of its box, and at
// .width when it is given. WebAssembly under Node with tests/web/fake_dom.js.
#include <emscripten.h>

#include <iostream>
#include <string>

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

void js(const std::string& code) { emscripten_run_script(code.c_str()); }
std::string ask(const std::string& code) { return emscripten_run_script_string(code.c_str()); }

int count(const std::string& part) {
    std::string html = ask("rxTest.html()");
    int n = 0;
    for (auto at = html.find(part); at != std::string::npos; at = html.find(part, at + part.size())) ++n;
    return n;
}
int drawnAt(int width) { return count("viewBox=\"0 0 " + std::to_string(width) + " "); }

Element Charts(const Props&) {
    auto [shown, setShown] = useState(true);
    auto [width, setWidth] = useState(0);
    const std::vector<std::string> labels{"Mon", "Tue"};
    std::vector<Element> parts{h("button", {{"id", "hide"}, {"onClick", [setShown] { setShown(false); }}}),
                               h("button", {{"id", "fix"}, {"onClick", [setWidth] { setWidth(500); }}}),
                               h("button", {{"id", "free"}, {"onClick", [setWidth] { setWidth(0); }}})};
    if (shown) {
        parts.push_back(charts::bar({.labels = labels, .series = {{.values = {1, 2}}}, .width = width}));
        parts.push_back(charts::line({.labels = labels, .series = {{.values = {1, 2}}}, .width = width}));
        parts.push_back(charts::pie({.labels = labels, .values = {1, 2}, .width = width}));
    }
    return h("div", {}, std::move(parts));
}

}  // namespace

int main() {
    js("rxTest.startWidth('figure', 300)");
    mountDom(h(Charts));
    CHECK(drawnAt(300) == 3);  // measured before the first paint
    CHECK(ask("rxTest.observers()") == "3");

    js("rxTest.resize('figure', 420, 0)");  // only this box changed
    CHECK(drawnAt(420) == 1 && drawnAt(300) == 2);
    js("rxTest.resize('figure', 960, 1)");  // wider than the old limit of 720
    CHECK(drawnAt(960) == 1);
    js("rxTest.resize('figure', 0, 1)");  // hidden (a closed tab): keeps the drawing
    CHECK(drawnAt(960) == 1);
    js("rxTest.resize('figure', 60, 0)");  // too narrow to draw in
    CHECK(drawnAt(120) == 1);
    js("rxTest.resize('figure', 60, 2)");  // the pie: room for its legend, 54 + 40 + 14 characters
    CHECK(drawnAt(185) == 1);

    js("rxTest.click('fix')");  // .width wins and the box isn't watched
    CHECK(drawnAt(500) == 3);
    CHECK(ask("rxTest.observers()") == "0");
    js("rxTest.resize('figure', 333, 0)");
    CHECK(drawnAt(500) == 3);

    js("rxTest.click('free')");  // and back: measured again
    CHECK(drawnAt(333) == 1);
    CHECK(ask("rxTest.observers()") == "3");

    js("rxTest.click('hide')");
    CHECK(ask("rxTest.observers()") == "0");

    std::cout << (failures ? "FAILED: " + std::to_string(failures) : std::string("OK, all tests passed")) << '\n';
    return failures ? 1 : 0;
}
