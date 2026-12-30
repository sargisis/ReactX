// reactx/testing.hpp tested with itself: Screen drives components like a user,
// RX_TEST / CHECK and the main() of reactx::testing run them.
#include <string>

#include "reactx/testing.hpp"
#include "reactx/ui.hpp"

using namespace rx;

namespace {

Element Counter(const Props&) {
    auto [count, setCount] = useState(0);
    return h("box", {}, {
        h("text", {}, {"Clicked " + std::to_string(count) + " times"}),
        ui::button({.label = "+1", .onClick = [setCount] { setCount([](int c) { return c + 1; }); }}),
    });
}

Element Greeter(const Props&) {
    auto [name, setName] = useState(std::string{});
    auto [saved, setSaved] = useState(std::string{});
    useKeyboard([setSaved, name](const KeyEvent& k) {
        if (k.ctrl && k.key == "s") {
            setSaved(name);
            return true;
        }
        return false;
    });
    return h("box", {}, {
        ui::input({.value = name, .onChange = [setName](const std::string& t) { setName(t); }, .label = "Name"}),
        h("text", {}, {"saved=" + saved}),
    });
}

Element Later(const Props&) {
    auto [done, setDone] = useState(false);
    useTimeout([setDone] { setDone(true); }, std::chrono::milliseconds(20));
    return h("text", {}, {done ? "ready" : "waiting"});
}

// A card whose title says the same as its button.
Element SignIn(const Props& p) {
    auto [in, setIn] = useState(false);
    return ui::card({.title = "Sign in", .children = {
        h("text", {}, {in ? "welcome" : "guest"}),
        ui::button({.label = "Sign in", .onClick = [setIn] { setIn(true); }, .disabled = p.get<bool>("disabled")}),
        ui::button({.label = "Sign in with a key", .onClick = [setIn] { setIn(true); }}),
    }});
}

}  // namespace

RX_TEST(click_finds_a_label_and_presses_it) {
    testing::Screen s(h(Counter));
    CHECK(s.shows("Clicked 0 times"));
    CHECK(s.click("+1"));
    CHECK(s.click("+1"));
    CHECK(s.shows("Clicked 2 times"));
    CHECK(!s.click("missing"));
}

RX_TEST(click_prefers_a_button_to_a_title_with_the_same_text) {
    testing::Screen s(h(SignIn));
    CHECK(s.shows("guest"));
    CHECK(s.click("Sign in"));
    CHECK(s.shows("welcome"));
}

RX_TEST(click_prefers_a_button_on_the_same_line) {
    int clicks = 0;
    testing::Screen s(h("box", {{"direction", "row"}}, {
        h("text", {}, {"Save: "}),
        ui::button({.label = "Save", .onClick = [&clicks] { ++clicks; }}),
    }));
    CHECK(s.click("Save"));
    CHECK(clicks == 1);
}

// A disabled button is still the one meant: not another button further down.
RX_TEST(click_on_a_disabled_button_does_nothing) {
    testing::Screen s(h(SignIn, {{"disabled", true}}));
    CHECK(s.click("Sign in"));
    CHECK(s.shows("guest"));
}

RX_TEST(click_takes_the_first_of_the_places_that_react) {
    std::string clicked;
    testing::Screen s(h("box", {}, {
        h("text", {}, {"Task"}),
        h("box", {{"onClick", Callback([&clicked] { clicked += "row "; })}}, {h("text", {}, {"Task 1"})}),
        ui::button({.label = "Task", .onClick = [&clicked] { clicked += "button "; }}),
    }));
    CHECK(s.click("Task"));
    CHECK(clicked == "row ");
}

RX_TEST(click_on_plain_text_and_on_a_field) {
    testing::Screen s(h("box", {}, {
        h("text", {}, {"only text"}),
        h("input", {{"value", "first"}}),
        h("input", {{"value", "second"}}),
    }));
    CHECK(s.click("only text"));  // nothing reacts to it, but it is on the screen
    NodeHandle before = s.renderer().focused();
    CHECK(s.click("second"));
    CHECK(s.renderer().focused() != before);
}

RX_TEST(press_and_type_go_through_shortcuts_and_the_focus) {
    testing::Screen s(h(Greeter));
    s.type("Аня 👋");
    s.press("Ctrl+s");
    CHECK(s.shows("saved=Аня 👋"));
    s.press("Backspace");
    s.press("Backspace");
    CHECK(s.shows("Name Аня") && !s.shows("Name Аня 👋"));
    CHECK(s.lines().size() >= 2);
}

RX_TEST(settle_runs_timers_that_are_due) {
    testing::Screen s(h(Later));
    CHECK(s.shows("waiting"));
    s.settle(std::chrono::milliseconds(40));
    CHECK(s.shows("ready"));
}

RX_TEST(use_window_size_is_the_screens_size) {
    const auto Size = [](const Props&) -> Element {
        WindowSize w = useWindowSize();
        return h("text", {}, {std::to_string(w.width) + "x" + std::to_string(w.height)});
    };
    testing::Screen s(h(Size), 40, 12);
    CHECK(s.shows("40x12"));
    s.resize(30, 8);
    CHECK(s.shows("30x8"));
}

RX_TEST(render_and_resize_redraw) {
    testing::Screen s(h("text", {}, {"one"}), 20, 4);
    s.render(h("text", {}, {"two"}));
    CHECK(s.shows("two") && !s.shows("one"));
    s.resize(3, 4);
    CHECK(s.lines().at(0) == "two");
}
