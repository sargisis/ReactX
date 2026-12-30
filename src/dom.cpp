// DOM backend: the C++ side keeps node ids, the JavaScript side (EM_JS below)
// keeps a Map from id to DOM node and forwards browser events back to C++.
#include "reactx/dom.hpp"

#include "reactx/contract.hpp"
#include "reactx/parse.hpp"

#include <emscripten.h>

#include <cstdio>
#include <exception>

#include <memory>
#include <ranges>
#include <string_view>
#include <string>
#include <variant>
#include <vector>

namespace {

// ---- JavaScript side ----

EM_JS(void, rx_js_init, (), {
    if (Module.rxNodes) return;
    Module.rxNodes = new Map();
    // Attributes that hold a URL, and React's test for a javascript: URL
    // (browsers skip leading control characters and spaces, and tabs or
    // newlines inside the scheme). No regex: EM_JS code goes through the
    // C preprocessor, where backslashes are risky.
    Module.rxUrlAttrs = new Set(["href", "src", "action", "formaction", "xlink:href", "poster", "cite"]);
    Module.rxIsJsUrl = function(s) {
        let i = 0;
        while (i < s.length && s.charCodeAt(i) <= 32) i++;
        const want = "javascript:";
        let k = 0;
        for (; i < s.length && k < want.length; i++) {
            const c = s.charCodeAt(i);
            if (c === 9 || c === 10 || c === 13) continue;
            if (s[i].toLowerCase() !== want[k]) return false;
            k++;
        }
        return k === want.length;
    };
    // A <select> can only take a value its options have: set it again as they arrive.
    Module.rxSyncSelect = function(el) {
        const sel = el && el.tagName === "OPTGROUP" ? el.parentNode : el;
        if (sel && sel.tagName === "SELECT" && sel.__rxValue !== undefined && sel.value !== sel.__rxValue) sel.value = sel.__rxValue;
    };
    // Fields whose value is live state the user edits (controlled); other tags get an attribute.
    Module.rxIsField = function(el) { return el.tagName === "INPUT" || el.tagName === "TEXTAREA" || el.tagName === "SELECT"; };
    Module.rxSetProp = function(el, name, kind, str, num) {
        if (name === "className") name = "class";
        if (name === "htmlFor") name = "for";
        if (name === "pointerCapture") name = "data-rx-capture";
        if (kind === 3 && Module.rxUrlAttrs.has(name) && Module.rxIsJsUrl(str)) {
            // Text from users must not run as code when clicked: block it, like React.
            console.error("ReactX blocked a javascript: URL in " + name + ": " + str);
            str = "about:blank#blocked";
        }
        if (name === "style") { el.style.cssText = kind === 3 ? str : ""; return; }
        // Becoming true scrolls the element into view (not while it is created: no jump on load).
        if (name === "scrollIntoView") {
            if (kind === 1 && num !== 0 && el.isConnected) el.scrollIntoView({block: "nearest", inline: "nearest"});
            return;
        }
        if (name === "value" && Module.rxIsField(el)) {
            const v = kind === 3 ? str : kind === 2 ? String(num) : "";
            el.__rxValue = v;
            if (el.value !== v) el.value = v;
            return;
        }
        if (name === "value" && el.tagName === "OPTION") {
            // An attribute, not el.value: a new <option> has no text yet, so its el.value
            // is already "" and value="" would never be written (its text would win later).
            el.setAttribute("value", kind === 3 ? str : kind === 2 ? String(num) : "");
            Module.rxSyncSelect(el.parentNode);
            return;
        }
        if (name === "checked") el.__rxChecked = kind === 1 && num !== 0;  // controlled, like value
        if (name === "checked" || name === "disabled" || name === "selected") { el[name] = kind === 1 && num !== 0; return; }
        if (kind === 1) {  // boolean attribute
            if (num !== 0) el.setAttribute(name, ""); else el.removeAttribute(name);
            return;
        }
        el.setAttribute(name, kind === 3 ? str : kind === 2 ? String(num) : "");
    };
});

EM_JS(void, rx_js_root, (double id, const char* selector), {
    const sel = UTF8ToString(selector);
    const el = document.querySelector(sel);
    if (!el) throw new Error("ReactX: no element matches " + sel);
    el.textContent = "";  // the app replaces a loading text or prerendered HTML
    el.__rxId = id;
    Module.rxNodes.set(id, el);
});

// SVG elements need the SVG namespace. These tags are SVG-only; "svg:text",
// "svg:a", "svg:title", "svg:style" spell the ones HTML also has.
EM_JS(void, rx_js_create_element, (double id, const char* tag), {
    if (!Module.rxSvgTags) Module.rxSvgTags = new Set(["svg", "g", "path", "circle", "ellipse", "line", "polyline",
        "polygon", "rect", "defs", "use", "symbol", "marker", "pattern", "mask", "clipPath", "linearGradient",
        "radialGradient", "stop", "tspan", "textPath", "foreignObject", "filter", "feGaussianBlur", "feOffset",
        "feBlend", "feColorMatrix", "feDropShadow", "animate", "animateTransform"]);
    const t = UTF8ToString(tag);
    const ns = "http://www.w3.org/2000/svg";
    const el = t.startsWith("svg:") ? document.createElementNS(ns, t.slice(4))
             : Module.rxSvgTags.has(t) ? document.createElementNS(ns, t)
             : document.createElement(t);
    el.__rxId = id;
    Module.rxNodes.set(id, el);
});

EM_JS(void, rx_js_create_text, (double id, const char* text), {
    Module.rxNodes.set(id, document.createTextNode(UTF8ToString(text)));
});

EM_JS(void, rx_js_set_text, (double id, const char* text), {
    Module.rxNodes.get(id).nodeValue = UTF8ToString(text);
});

EM_JS(void, rx_js_set_prop, (double id, const char* name, int kind, const char* str, double num), {
    Module.rxSetProp(Module.rxNodes.get(id), UTF8ToString(name), kind, kind === 3 ? UTF8ToString(str) : "", num);
});

EM_JS(void, rx_js_remove_prop, (double id, const char* name), {
    const el = Module.rxNodes.get(id);
    const n = UTF8ToString(name);
    if (n === "style") el.style.cssText = "";
    else if (n === "scrollIntoView") {}
    else if (n === "value" && Module.rxIsField(el)) { delete el.__rxValue; el.value = ""; }
    else if (n === "checked" || n === "disabled" || n === "selected") { el[n] = false; if (n === "checked") delete el.__rxChecked; }
    else el.removeAttribute(n === "className" ? "class" : n === "htmlFor" ? "for" : n === "pointerCapture" ? "data-rx-capture" : n);
});

// Focusable elements inside `el`, in tab order (enough for dialogs).
EM_JS(void, rx_js_init_focus, (), {
    if (Module.rxFocusables) return;
    Module.rxFocusables = function(el) {
        return Array.from(el.querySelectorAll("button, input, select, textarea, a[href], [tabindex]"))
            .filter(function(n) { return !n.disabled && n.getAttribute("tabindex") !== "-1"; });
    };
});

// beforeId: the node that will follow the child (0 = the end); -1: use index.
EM_JS(void, rx_js_insert, (double parentId, double childId, int index, double beforeId), {
    const parent = Module.rxNodes.get(parentId);
    const child = Module.rxNodes.get(childId);
    const fresh = !child.parentNode;
    if (beforeId >= 0) {
        // insertBefore moves a node that is already there: no removeChild, no index lookup.
        parent.insertBefore(child, beforeId ? Module.rxNodes.get(beforeId) : null);
    } else {
        if (child.parentNode === parent) parent.removeChild(child);
        parent.insertBefore(child, parent.childNodes[index] || null);
    }
    Module.rxSyncSelect(parent);
    // data-rx-trap (dialogs): move focus inside when it appears, remember where it was.
    if (fresh && child.getAttribute && child.getAttribute("data-rx-trap") !== null) {
        child.__rxPrevFocus = document.activeElement;
        const focusFirst = function() {
            const first = Module.rxFocusables(child)[0];
            if (first) first.focus();
        };
        // Already on the page: focus now; otherwise once its parent is attached.
        if (child.isConnected) focusFirst(); else queueMicrotask(focusFirst);
    }
});

EM_JS(void, rx_js_remove, (double parentId, double childId), {
    const parent = Module.rxNodes.get(parentId);
    const child = Module.rxNodes.get(childId);
    if (child.parentNode === parent) parent.removeChild(child);
    // A dialog closed: give focus back to where it was.
    const prev = child.__rxPrevFocus;
    if (prev && prev.focus && prev.isConnected !== false) prev.focus();
});

EM_JS(int, rx_js_focus, (double id), {
    const el = Module.rxNodes.get(id);
    if (!el || !el.focus || !el.isConnected) return 0;
    el.focus();
    return document.activeElement === el ? 1 : 0;
});

EM_JS(int, rx_js_scroll_into_view, (double id), {
    const el = Module.rxNodes.get(id);
    if (!el || !el.scrollIntoView || !el.isConnected) return 0;
    el.scrollIntoView({block: "nearest", inline: "nearest"});
    return 1;
});

// 0 top, 1 left, 2 scrollHeight, 3 scrollWidth, 4 clientHeight, 5 clientWidth; -1 if not on the page.
EM_JS(int, rx_js_scroll_metric, (double id, int which), {
    const el = Module.rxNodes.get(id);
    if (!el || !el.isConnected || el.scrollTop === undefined) return -1;
    switch (which) {
        case 0: return Math.round(el.scrollTop);
        case 1: return Math.round(el.scrollLeft);
        case 2: return el.scrollHeight;
        case 3: return el.scrollWidth;
        case 4: return el.clientHeight;
        default: return el.clientWidth;
    }
});

EM_JS(int, rx_js_scroll_to, (double id, int top), {
    const el = Module.rxNodes.get(id);
    if (!el || !el.isConnected || el.scrollTop === undefined) return 0;
    el.scrollTop = top;
    return 1;
});

EM_JS(void, rx_js_destroy, (double id), {
    Module.rxNodes.delete(id);
});

// One delegated listener per event type on the container.
EM_JS(void, rx_js_listen, (int app, double rootId), {
    const root = Module.rxNodes.get(rootId);
    // One app per container: an app mounted here before stops listening.
    if (root.__rxUnlisten) root.__rxUnlisten();
    const listeners = [];
    const on = function(type, fn, options) {
        root.addEventListener(type, fn, options);
        listeners.push([type, fn, options]);
    };
    root.__rxUnlisten = function() {
        for (const l of listeners) root.removeEventListener(l[0], l[1], l[2]);
    };
    const keyName = function(k) {
        return { ArrowUp: "Up", ArrowDown: "Down", ArrowLeft: "Left", ArrowRight: "Right", Esc: "Escape" }[k] || k;
    };
    // Like React: the handler of the target runs, then those of all its
    // ancestors. An element with data-rx-self only gets clicks on itself
    // (a dialog backdrop must not close on clicks inside the dialog). One with
    // data-rx-skip-controls doesn't get clicks and keys that come from a control
    // inside it (a checkbox or a button in a clickable table row).
    const send = function(e, name, text) {
        const path = [];
        let control = false;
        for (let el = e.target; el; el = el.parentNode) {
            const selfOnly = name === "onClick" && el !== e.target && el.getAttribute("data-rx-self") !== null;
            const fromControl = control && (name === "onClick" || name === "onKey") && el.getAttribute("data-rx-skip-controls") !== null;
            if (el.__rxId !== undefined && !selfOnly && !fromControl) path.push(el.__rxId);
            if (el === root) break;
            if (["INPUT", "BUTTON", "A", "SELECT", "TEXTAREA", "LABEL"].includes(el.tagName) || el.isContentEditable) control = true;
        }
        let handled = false;
        for (const id of path) {
            if (!Module.rxNodes.has(id)) continue;  // removed by an earlier handler
            handled = Module.ccall("rx_dom_event", "number",
                ["number", "number", "string", "string", "number", "number", "number"],
                [app, id, name, text, e.ctrlKey ? 1 : 0, e.altKey ? 1 : 0, e.shiftKey ? 1 : 0]) !== 0 || handled;
        }
        return handled;
    };
    // Keep controlled inputs in sync with the value from C++ state.
    const resync = function(el) {
        if (el && el.__rxValue !== undefined && el.value !== el.__rxValue) el.value = el.__rxValue;
    };
    // A checkbox or radio with a `checked` prop shows the C++ state: if
    // onChange didn't change it, the click is undone (a radio also unchecked
    // the others of its group).
    const resyncChecked = function(el) {
        const group = el.type === "radio" && el.name
            ? Array.from(root.querySelectorAll("input")).filter(function(r) { return r.type === "radio" && r.name === el.name; })
            : [el];
        for (const r of group)
            if (r.__rxChecked !== undefined && r.checked !== r.__rxChecked) r.checked = r.__rxChecked;
    };
    on("click", function(e) {
        // Router links: stay on the page (unless the user wants a new tab).
        for (let el = e.target; el && el !== root; el = el.parentNode) {
            if (el.getAttribute && el.getAttribute("data-rx-link") !== null) {
                if (!e.ctrlKey && !e.metaKey && !e.shiftKey && !e.button) e.preventDefault();
                else return;  // the browser opens it; don't navigate here too
                break;
            }
        }
        send(e, "onClick", "");
    });
    // A <select> fires input and then change: keep the user's choice until
    // onChange has seen it, and only then snap back to the C++ value.
    on("input", function(e) {
        send(e, "onInput", e.target.value ?? "");
        if (e.target.tagName !== "SELECT") resync(e.target);
    });
    on("change", function(e) {
        const t = e.target;
        const box = t.type === "checkbox" || t.type === "radio";
        send(e, "onChange", box ? (t.checked ? "true" : "false") : (t.value ?? ""));
        if (t.tagName === "SELECT") resync(t);
        if (box) resyncChecked(t);
    });
    // No preventDefault: typing must keep working even if a parent has onKey.
    on("keydown", function(e) {
        if (e.isComposing) return;
        if (e.key === "Tab") {  // keep Tab inside the last open dialog
            const traps = root.querySelectorAll("[data-rx-trap]");
            const trap = traps[traps.length - 1];
            if (trap) {
                const items = Module.rxFocusables(trap);
                const i = items.indexOf(document.activeElement);
                if (items.length && (i < 0 || (e.shiftKey && i === 0) || (!e.shiftKey && i === items.length - 1))) {
                    e.preventDefault();
                    items[e.shiftKey ? items.length - 1 : 0].focus();
                }
            }
        }
        send(e, "onKey", keyName(e.key));
    });
    on("submit", function(e) { e.preventDefault(); send(e, "onSubmit", ""); });
    // Pointer: bubbles like the others, with the position relative to each
    // element in turn ("x,y,localX,localY,button,buttons,type", whole pixels).
    const sendPointer = function(e, name) {
        const path = [];
        for (let el = e.target; el; el = el.parentNode) {
            if (el.__rxId !== undefined) path.push(el);
            if (el === root) break;
        }
        let handled = false;
        for (const el of path) {
            if (!Module.rxNodes.has(el.__rxId)) continue;
            const r = el.getBoundingClientRect ? el.getBoundingClientRect() : { left: 0, top: 0 };
            const text = [e.clientX, e.clientY, e.clientX - r.left, e.clientY - r.top].map(Math.round)
                .concat([e.button, e.buttons, e.pointerType || "mouse"]).join(",");
            handled = Module.ccall("rx_dom_event", "number",
                ["number", "number", "string", "string", "number", "number", "number"],
                [app, el.__rxId, name, text, e.ctrlKey ? 1 : 0, e.altKey ? 1 : 0, e.shiftKey ? 1 : 0]) !== 0 || handled;
        }
        return handled;
    };
    // pointerCapture (data-rx-capture): a press keeps the pointer there until
    // the release, even outside the element, so a slider doesn't break.
    on("pointerdown", function(e) {
        for (let el = e.target; el && el !== root; el = el.parentNode) {
            if (el.getAttribute && el.getAttribute("data-rx-capture") !== null) {
                try { el.setPointerCapture(e.pointerId); } catch (err) {}
                break;
            }
        }
        sendPointer(e, "onPointerDown");
    });
    on("pointermove", function(e) { sendPointer(e, "onPointerMove"); });
    on("pointerup", function(e) { sendPointer(e, "onPointerUp"); });
    on("pointercancel", function(e) { sendPointer(e, "onPointerUp"); });  // a touch became a scroll
    // onMouseEnter / onMouseLeave don't bubble (like React): each element the
    // pointer entered or left gets its own, outer first on enter, inner first on leave.
    const hoverOne = function(el, name) {
        if (el.__rxId !== undefined && Module.rxNodes.has(el.__rxId))
            Module.ccall("rx_dom_event", "number", ["number", "number", "string", "string", "number", "number", "number"],
                         [app, el.__rxId, name, "", 0, 0, 0]);
    };
    const outside = function(from, other) {  // from and its ancestors up to root that don't hold `other`
        const list = [];
        for (let el = from; el; el = el.parentNode) {
            if (other && el.contains && el.contains(other)) break;
            list.push(el);
            if (el === root) break;
        }
        return list;
    };
    on("mouseout", function(e) {
        for (const el of outside(e.target, e.relatedTarget)) hoverOne(el, "onMouseLeave");
    });
    on("mouseover", function(e) {
        for (const el of outside(e.target, e.relatedTarget).reverse()) hoverOne(el, "onMouseEnter");
    });
    // Focus: focusin / focusout bubble (like React's onFocus / onBlur).
    on("focusin", function(e) { send(e, "onFocus", ""); });
    on("focusout", function(e) { send(e, "onBlur", ""); });
    // Scroll doesn't bubble: only the scrolled element's onScroll runs (like React).
    // Captured on the root, so scrolling inside any element of the app is seen.
    on("scroll", function(e) {
        const t = e.target;
        if (!t || t.__rxId === undefined || !Module.rxNodes.has(t.__rxId)) return;
        const pos = [t.scrollTop, t.scrollLeft, t.scrollHeight, t.scrollWidth, t.clientHeight, t.clientWidth]
            .map(function(v) { return Math.round(v || 0); }).join(",");
        Module.ccall("rx_dom_event", "number", ["number", "number", "string", "string", "number", "number", "number"],
                     [app, t.__rxId, "onScroll", pos, 0, 0, 0]);
    }, {capture: true, passive: true});
});

// ---- C++ side ----

rx::NodeHandle nextId = 1;

double js(rx::NodeHandle h) { return static_cast<double>(h); }

std::vector<rx::Root*>& apps() {
    static std::vector<rx::Root*> list;
    return list;
}

struct DomApp {
    rx::DomRenderer renderer;
    rx::Root root;
    explicit DomApp(const std::string& container) : renderer(container), root(renderer) {}
};

}  // namespace

namespace {

// "top,left,scrollHeight,scrollWidth,clientHeight,clientWidth" from the page.
rx::ScrollEvent scrollEvent(std::string_view text) {
    int values[6] = {};
    std::size_t i = 0;
    for (auto part : std::views::split(text, ',')) {
        if (i == 6) break;
        values[i++] = rx::parseNumber<int>(std::string_view(part.begin(), part.end())).value_or(0);
    }
    return {.top = values[0], .left = values[1], .scrollHeight = values[2], .scrollWidth = values[3],
            .clientHeight = values[4], .clientWidth = values[5]};
}

// "x,y,localX,localY,button,buttons,type" from the page.
rx::PointerEvent pointerEvent(std::string_view text) {
    rx::PointerEvent e;
    int values[6] = {};
    std::size_t i = 0;
    for (auto part : std::views::split(text, ',')) {
        std::string_view v(part.begin(), part.end());
        if (i < 6) values[i] = rx::parseNumber<int>(v).value_or(0);
        else if (i == 6 && !v.empty()) e.type = std::string(v);
        ++i;
    }
    e.x = values[0];
    e.y = values[1];
    e.localX = values[2];
    e.localY = values[3];
    e.button = values[4];
    e.buttons = values[5];
    return e;
}

}  // namespace

namespace {
// A C++ exception that leaves the program reaches the browser as
// "Uncaught {stack: undefined}": its message is lost. Called in a catch
// block: prints the message first (stderr is the console's error log), then
// lets the exception go on as before.
[[noreturn, gnu::noinline]] void rethrowReported() {
    try {
        throw;
    } catch (const std::exception& e) {
        std::fputs("uncaught exception: ", stderr);
        std::fputs(e.what(), stderr);
        std::fputs("\n", stderr);
        throw;
    }
}
}  // namespace

// Called from JavaScript for every DOM event. Returns 1 if a handler ran.
extern "C" EMSCRIPTEN_KEEPALIVE int rx_dom_event(int app, double node, const char* event, const char* text, int ctrl,
                                                  int alt, int shift) {
    if (app < 0 || static_cast<std::size_t>(app) >= apps().size()) return 0;
    rx::Root& root = *apps()[static_cast<std::size_t>(app)];
    auto handle = static_cast<rx::NodeHandle>(node);
    std::string name = event;
    rx::EventData data;
    if (name == "onKey")
        data = rx::KeyEvent{.key = text, .ctrl = ctrl != 0, .alt = alt != 0, .shift = shift != 0};
    else if (name == "onInput" || name == "onChange")
        data = std::string(text);
    else if (name == "onScroll")
        data = scrollEvent(text);
    else if (name.starts_with("onPointer")) {
        auto e = pointerEvent(text);
        e.ctrl = ctrl != 0;
        e.alt = alt != 0;
        e.shift = shift != 0;
        data = std::move(e);
    }
    try {
        return root.dispatch(handle, name, data) ? 1 : 0;
    } catch (...) {
        rethrowReported();
    }
}

namespace rx {

DomRenderer::DomRenderer(std::string container) : root_(nextId++) {
    rx_js_init();
    rx_js_init_focus();
    rx_js_root(js(root_), container.c_str());
}

NodeHandle DomRenderer::createElement(std::string_view type) {
    NodeHandle h = nextId++;
    rx_js_create_element(js(h), std::string(type).c_str());
    return h;
}

NodeHandle DomRenderer::createText(std::string_view text) {
    NodeHandle h = nextId++;
    rx_js_create_text(js(h), std::string(text).c_str());
    return h;
}

void DomRenderer::setText(NodeHandle node, std::string_view text) {
    rx_js_set_text(js(node), std::string(text).c_str());
}

void DomRenderer::setProp(NodeHandle node, std::string_view name, const PropValue& value) {
    std::string n(name);
    if (const auto* b = std::get_if<bool>(&value)) rx_js_set_prop(js(node), n.c_str(), 1, "", *b ? 1 : 0);
    else if (const auto* i = std::get_if<std::int64_t>(&value))
        rx_js_set_prop(js(node), n.c_str(), 2, "", static_cast<double>(*i));
    else if (const auto* d = std::get_if<double>(&value)) rx_js_set_prop(js(node), n.c_str(), 2, "", *d);
    else if (const auto* s = std::get_if<std::string>(&value)) rx_js_set_prop(js(node), n.c_str(), 3, s->c_str(), 0);
    else rx_js_remove_prop(js(node), n.c_str());
}

void DomRenderer::removeProp(NodeHandle node, std::string_view name) {
    rx_js_remove_prop(js(node), std::string(name).c_str());
}

void DomRenderer::insertChild(NodeHandle parent, NodeHandle child, std::size_t index) {
    rx_js_insert(js(parent), js(child), static_cast<int>(index), -1);
}

void DomRenderer::insertBefore(NodeHandle parent, NodeHandle child, NodeHandle before, std::size_t index) {
    rx_js_insert(js(parent), js(child), static_cast<int>(index), js(before));
}

void DomRenderer::removeChild(NodeHandle parent, NodeHandle child) { rx_js_remove(js(parent), js(child)); }

void DomRenderer::destroyNode(NodeHandle node) { rx_js_destroy(js(node)); }

void flushDom() {
    try {
        for (Root* root : apps()) root->flush();
    } catch (...) {
        rethrowReported();
    }
}

bool DomRenderer::focus(NodeHandle node) { return rx_js_focus(js(node)) != 0; }
bool DomRenderer::scrollIntoView(NodeHandle node) { return rx_js_scroll_into_view(js(node)) != 0; }

std::optional<ScrollEvent> DomRenderer::scrollMetrics(NodeHandle node) {
    double id = js(node);
    if (rx_js_scroll_metric(id, 0) < 0) return std::nullopt;
    return ScrollEvent{.top = rx_js_scroll_metric(id, 0), .left = rx_js_scroll_metric(id, 1),
                       .scrollHeight = rx_js_scroll_metric(id, 2), .scrollWidth = rx_js_scroll_metric(id, 3),
                       .clientHeight = rx_js_scroll_metric(id, 4), .clientWidth = rx_js_scroll_metric(id, 5)};
}

bool DomRenderer::scrollTo(NodeHandle node, int top) { return rx_js_scroll_to(js(node), top) != 0; }

// ---- prerendering (the same program under Node) ----

// The arguments after --reactx-prerender, one per line: the page to fill
// (a copy of the built index.html), the output folder, then the routes.
// 0 in a browser or a normal Node run.
EM_JS(char*, rx_js_prerender_args, (), {
    if (typeof process === "undefined" || !process.argv) return 0;
    const at = process.argv.indexOf("--reactx-prerender");
    return at < 0 ? 0 : stringToNewUTF8(process.argv.slice(at + 1).join("\n"));
});

namespace detail {
std::string& prerenderHead() {
    static std::string head;
    return head;
}
void addPrerenderHead(const std::string& html) { prerenderHead() += html; }
// Set by src/prerender.cpp, which only the Node build of an app links
// (reactx::prerender): normal apps don't carry renderToString and the router.
Prerenderer& prerenderer() {
    static Prerenderer p = nullptr;
    return p;
}
}  // namespace detail



Root& mountDom(Element element, const std::string& container) {
    REACTX_PRE(!container.empty());
    if (char* args = rx_js_prerender_args()) {  // under Node at build time: write the pages and stop
        std::string a(args);
        std::free(args);
        std::fflush(stdout);
        if (!detail::prerenderer()) {
            std::fputs("reactx prerender: this build doesn't link reactx::prerender\n", stderr);
            std::exit(2);
        }
        std::exit(detail::prerenderer()(element, a));
    }
    // One app per container. Mounting again unmounts the old app first, so
    // its effect cleanups run (timers, sockets) before the new app starts.
    static std::vector<std::pair<std::string, DomApp*>> byContainer;
    for (auto& [name, app] : byContainer) {
        if (name != container) continue;
        try {
            app->root.render(Element{});
            app->root.render(std::move(element));
        } catch (...) {
            rethrowReported();
        }
        return app->root;
    }
    // Lives for the whole page: the runtime keeps running after main().
    auto* app = new DomApp(container);
    byContainer.emplace_back(container, app);
    int index = static_cast<int>(apps().size());
    apps().push_back(&app->root);
    rx_js_listen(index, js(app->renderer.rootNode()));
    try {
        app->root.render(std::move(element));
    } catch (...) {
        rethrowReported();
    }
    return app->root;
}

}  // namespace rx
