// reactx::dnd: a click inside an item reorders nothing, a drag still does.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "reactx/testing.hpp"
#include "reactx/ui.hpp"
#include "rx/dnd.hpp"

using namespace rx;
using Action = MouseInput::Action;
using Ids = std::vector<std::string>;

namespace {

int reorders = 0;
int clicks = 0;
Ids current;
Setter<Ids>* refetch = nullptr;  // changes the list from outside, like an answer of a server

Element Board(const Props&) {
    auto [order, setOrder] = useState(Ids{"a", "b", "c"});
    auto& setter = useRef<std::optional<Setter<Ids>>>();
    if (!setter) setter.emplace(setOrder);
    refetch = &*setter;
    current = order;
    return dnd::sortable({
        .ids = order,
        .item = [](const std::string& id, bool) {
            return h("box", {{"direction", "row"}},
                     {h("text", {}, {"card " + id + " "}), ui::button({.label = "Move " + id, .onClick = [] { ++clicks; }})});
        },
        .onChange = [setOrder](Ids next) {
            ++reorders;
            setOrder(std::move(next));
        },
    });
}

struct Fixture {
    testing::Screen screen{h(Board), 40, 8};
    Fixture() { reorders = clicks = 0; }

    std::pair<int, int> at(const std::string& text) const {
        auto lines = screen.lines();
        for (std::size_t y = 0; y < lines.size(); ++y)
            if (auto x = lines[y].find(text); x != std::string::npos) return {static_cast<int>(x), static_cast<int>(y)};
        return {-1, -1};
    }
    void mouse(Action action, std::pair<int, int> p, bool held = false) {
        screen.renderer().handleMouse(screen.root(), MouseInput{.action = action, .x = p.first, .y = p.second, .held = held});
    }
    void list(Ids ids) {
        (*refetch)(std::move(ids));
        screen.settle();
    }
};

}  // namespace

RX_TEST(click_on_a_button_reorders_nothing) {
    Fixture f;
    for (const char* label : {"Move a", "Move b", "Move c"}) CHECK(f.screen.click(label));
    CHECK(clicks == 3);
    CHECK(reorders == 0);
}

// The list gets a new order between the press and the release.
RX_TEST(list_changes_during_a_click) {
    Fixture f;
    auto p = f.at("Move b");
    f.mouse(Action::Down, p);
    f.list({"b", "c", "a"});
    f.mouse(Action::Up, p);
    CHECK(reorders == 0);
    CHECK((current == Ids{"b", "c", "a"}));
}

// The pointer stays in place and another item comes under it. A browser then
// sends the enter events and a move with the same position; it happened with
// an open ui::menu that hangs over the next item.
RX_TEST(another_item_under_a_still_pointer) {
    Fixture f;
    auto p = f.at("Move b");
    f.mouse(Action::Down, p);
    f.list({"b", "c", "a"});
    f.mouse(Action::Move, p, true);
    f.mouse(Action::Up, p);
    CHECK(reorders == 0);
    // The press is over: moving on without a button lifts nothing.
    f.mouse(Action::Move, f.at("card a"));
    CHECK(!f.screen.shows("»"));
}

RX_TEST(drag_reorders) {
    Fixture f;
    f.mouse(Action::Down, f.at("card a"));
    CHECK(!f.screen.shows("»"));
    f.mouse(Action::Move, f.at("card b"), true);
    f.mouse(Action::Move, f.at("card c"), true);
    CHECK(f.screen.shows("» card a"));
    CHECK(f.screen.shows("↓ card c"));
    f.mouse(Action::Up, f.at("card c"));
    CHECK(reorders == 1);
    CHECK((current == Ids{"b", "c", "a"}));
    CHECK(!f.screen.shows("»"));
}

RX_TEST(drag_back_to_its_place_reorders_nothing) {
    Fixture f;
    f.mouse(Action::Down, f.at("card a"));
    f.mouse(Action::Move, f.at("card b"), true);
    f.mouse(Action::Move, f.at("card a"), true);
    f.mouse(Action::Up, f.at("card a"));
    CHECK(reorders == 0);
}

// The drop goes to the marked item, wherever it is by then.
RX_TEST(list_changes_during_a_drag) {
    Fixture f;
    f.mouse(Action::Down, f.at("card a"));
    f.mouse(Action::Move, f.at("card b"), true);
    auto p = f.at("card b");
    f.list({"new", "a", "b", "c"});
    f.mouse(Action::Up, p);
    CHECK(reorders == 1);
    CHECK((current == Ids{"new", "b", "a", "c"}));
}
