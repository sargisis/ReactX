<div align="center">

<img src=".github/assets/logo.svg" width="88" alt="ReactX">

# ReactX

**React на C++. Один и тот же код компонентов — в терминале и в браузере.**

**Русский** · [English](README.md)

[![CI](https://github.com/sargisis/ReactX/actions/workflows/pages.yml/badge.svg)](https://github.com/sargisis/ReactX/actions/workflows/pages.yml)
[![Версия](https://img.shields.io/github/v/tag/sargisis/ReactX?sort=semver&label=%D0%B2%D0%B5%D1%80%D1%81%D0%B8%D1%8F&color=f5a524)](CHANGELOG.ru.md)
[![C++26](https://img.shields.io/badge/C%2B%2B-26-0d0f12?logo=cplusplus)](https://sargisis.github.io/ReactX/docs/safety)
[![WebAssembly](https://img.shields.io/badge/WebAssembly-Emscripten-654ff0?logo=webassembly&logoColor=white)](https://sargisis.github.io/ReactX/docs/browser)
[![Сайт](https://img.shields.io/badge/%D1%81%D0%B0%D0%B9%D1%82-sargisis.github.io%2FReactX-b45309)](https://sargisis.github.io/ReactX/)
[![Лицензия: MIT или Apache-2.0](https://img.shields.io/badge/%D0%BB%D0%B8%D1%86%D0%B5%D0%BD%D0%B7%D0%B8%D1%8F-MIT%20%7C%20Apache--2.0-6b675e)](#лицензия)

[Сайт и документация](https://sargisis.github.io/ReactX/) · [Быстрый старт](#быстрый-старт) · [Примеры](examples) · [Изменения](CHANGELOG.ru.md) · [Для AI-помощников](#для-ai-помощников)

<img src=".github/assets/two-backends.svg" width="860" alt="Один компонент: в терминале и в браузере">

</div>

## Почему ReactX

- **Как React, только C++.** Компоненты — обычные функции, состояние — хуки, изменения вносит reconciler с ключами и пакетными обновлениями.
- **Один код — два мира.** Терминал (ANSI, Flexbox на Yoga, фокус, клавиатура) и браузер (WebAssembly + DOM). Готовые компоненты `rx::ui` выглядят уместно и там, и там.
- **Типы ловят ошибки.** Props — своя структура: `h(Counter, {.start = 5})`. Опечатку в имени поля или неверный тип найдёт компилятор, а не пользователь.
- **Весь стек на C++.** Роутер, `useFetch`, свой JSON (с рефлексией), HTTP-сервер и CLI `reactx` — без Node, npm и webpack. Счётчик в браузере — это `.wasm` на 93 КБ (41 КБ по сети, gzip).
- **Современный и строгий C++.** Контракты, `std::expected` для ошибок, hardening стандартной библиотеки; каждый push проверяется под ASan, UBSan и ThreadSanitizer.
- **Этот сайт тоже на ReactX:** [sargisis.github.io/ReactX](https://sargisis.github.io/ReactX/).

### ReactX или Preact?

Если вы пишете веб-приложение и команда пишет на JavaScript — берите Preact (или React): он меньше, а экосистема огромная. ReactX — для случаев, когда смысл именно в C++.

| | ReactX | Preact |
|---|---|---|
| Приложение-счётчик по сети (gzip) | ~47 КБ (41 КБ `.wasm` + 6 КБ `.js`) | ~5 КБ (библиотека с хуками ~4–5 КБ) |
| До первой отрисовки | `.wasm` скачивается и компилируется; пререндер (`renderToString`, ниже) это прячет | JS разбирается и выполняется |
| Язык, типы | C++: props — структуры, их проверяет компилятор | JavaScript / TypeScript |
| Работает ещё и в терминале | да, те же компоненты | нет |
| JavaScript-библиотеки | через `useNodeRef` + `rx::domElement` ([демо с Chart.js](examples/web_chart.cpp)) | напрямую, npm |
| Рендер на сервере | `renderToString` (гидратации пока нет) | `preact-render-to-string` + гидратация |

ReactX стоит выбрать, когда логика уже на C++ (симуляция, парсер, движок, код, общий с десктопной или встраиваемой программой), когда один интерфейс должен работать и в терминале, и в браузере, или когда команда пишет на C++ и не хочет JavaScript-инструментов. Замерено на `web_counter` из этого репозитория (Release, `-Oz`); цифра Preact — размер, который публикуют его авторы.

## Быстрый старт

**Одной строкой** (Linux x86-64):

```sh
curl -fsSL https://sargisis.github.io/ReactX/install.sh | sh
```

Команда скачивает готовый `reactx` в `~/.local/bin`, затем `reactx install` скачивает компилятор для браузера (Emscripten) и, если в системе их нет, CMake и Ninja в `~/.reactx` — без sudo, как npm. `reactx build` и `reactx dev` находят их сами (без `source emsdk_env.sh`). Нужны `curl`, `git`, `python3`, `tar` и `xz` (`xz-utils` в Debian/Ubuntu); `reactx install --check` показывает, что уже есть. Терминальным приложениям нужен ещё GCC 16+ из пакетного менеджера.

**Уже установлен?** Новейший релиз: `reactx upgrade` (v0.14.0 и новее; раньше — запустите строку выше ещё раз), затем `reactx update` в каждом проекте. `reactx` сам раз в день сообщает, когда вышла новая версия.

**Вручную** или на других платформах:

- **Arch Linux**:
  ```sh
  sudo pacman -S gcc cmake ninja git emscripten
  ```
  Скачайте готовый `reactx` из [GitHub Releases](https://github.com/sargisis/ReactX/releases) (положите в `~/.local/bin/`) или соберите из исходников.

- **macOS (Homebrew)**:
  ```sh
  brew install cmake ninja git gcc emscripten
  ```
  Соберите `reactx` из исходников: `cmake --preset release -DCMAKE_CXX_COMPILER=g++-16 && cmake --build --preset release && cmake --install build/release --prefix ~/.local` (Homebrew называет компилятор по старшей версии: `brew install gcc` даёт `g++-16`; проверить — `ls $(brew --prefix)/bin/g++-*`).

- **Windows (WSL 2)**:
  В PowerShell от администратора выполните `wsl --install`. Внутри WSL (Ubuntu/Arch) установите инструменты: `sudo apt install cmake ninja-build gcc-16 git` и Emscripten. Локальный сервер `http://127.0.0.1:8090/` открывается прямо в браузере Windows.

- **Ubuntu / Debian**:
  Готовый `reactx` для Linux x86-64 — архив в [GitHub Releases](https://github.com/sargisis/ReactX/releases) (`tar xzf reactx-*-linux-x86_64.tar.gz && cp reactx-*/bin/* ~/.local/bin/`). Для веб-проектов нужны [Emscripten](https://emscripten.org) 6+, CMake 3.28+ и Ninja; для терминальных — GCC 16+.

- **Docker** — всё внутри (GCC 16, Emscripten, `reactx`):
  ```sh
  docker run --rm -it -u "$(id -u):$(id -g)" -v "$PWD:/app" -p 8090:8090 ghcr.io/sargisis/reactx
  ```
  Внутри — `reactx dev --host 0.0.0.0`, чтобы страница открылась снаружи. Проекты из `reactx new` открываются в VS Code «Reopen in Container» и в GitHub Codespaces (`.devcontainer/`).

- **Из исходников** (GCC 15+, CMake 3.28+, Ninja; CLI `reactx` нужен GCC 16+):
  ```sh
  git clone https://github.com/sargisis/ReactX.git && cd ReactX
  cmake --preset release -DCMAKE_CXX_COMPILER=g++-16 && cmake --build --preset release
  cmake --install build/release --prefix ~/.local          # ~/.local/bin/reactx
  ```

```sh
reactx new my-app && cd my-app      # веб-проект (или --terminal)
reactx dev                          # сервер на C++, пересборка и обновление страницы при сохранении
```

Откройте http://127.0.0.1:8090/ и правьте `src/app.cpp` (компоненты; `main.cpp` только запускает их, `tests/` проверяет их через `reactx test`). `reactx build --native` собирает те же компоненты для терминала — тогда `main` выбирает точку входа: `mountDom` есть только в браузере (нативно это понятная ошибка компиляции), в терминале — `TerminalApp`:

```cpp
#ifdef __EMSCRIPTEN__
    mountDom(h(App));
#else
    TerminalApp app;  app.run(h(App));   // #include "reactx/terminal.hpp"
#endif
```

Дальше:

```sh
reactx build                        # build/web/dist — файлы для любого хостинга; печатает размер .wasm
                                    # и предупреждает о std::format / печати double (~100 КБ каждое);
                                    # (v1.1) set(REACTX_WEB_LTO ON) в CMakeLists.txt: на ~5% меньше, пересборка дольше
reactx test                         # собрать и запустить tests/*.cpp (reactx/testing.hpp); reactx test <имя> — часть
reactx add magic_enum https://github.com/Neargye/magic_enum.git --rev v0.9.8 --target magic_enum::magic_enum
# (v1.2.0+) библиотеки из library/: target_link_libraries(<app> PRIVATE reactx::charts reactx::i18n) в CMakeLists.txt
reactx update                       # перевести проект на новейший релиз ReactX
reactx upgrade                      # заменить сам reactx новейшим релизом
reactx install [--check]            # скачать Emscripten (+ CMake, Ninja, если их нет) в ~/.reactx
reactx dev --proxy http://127.0.0.1:5000   # /api — на свой бэкенд (Flask, Django, Express, ...)
```

### Редактор

Подсветка ошибок в редакторе — через **clangd**: он понимает C++26 так же, как компилятор, и берёт флаги из настоящей сборки. Встроенный IntelliSense расширения C/C++ от Microsoft C++26 и GCC 16 не знает и подчёркивает правильный код («такого нет»).

`reactx new` уже кладёт в проект `.clangd` и `.vscode/`: установите расширение **clangd** (VS Code предложит сам), выполните один раз `reactx build` — и ошибки в редакторе совпадут с ошибками сборки. Для веб-проекта используется clangd из Emscripten (`$EMSDK/upstream/bin/clangd`), отдельно ставить ничего не нужно. В проект, созданный до v0.8.1, скопируйте `.clangd` и `.vscode/` из нового (`reactx new tmp`).

## Как выглядит код

```cpp
#include <string>
#include "reactx/dom.hpp"       // mountDom — браузер
#include "reactx/reactx.hpp"    // Element, h, хуки, контекст, memo
using namespace rx;

struct TodoProps {
    std::string title{};
    bool done = false;
    Callback onToggle{};
};

Element Todo(const TodoProps& p) {
    return h("li", {{"className", p.done ? "done" : ""}, {"onClick", p.onToggle}}, {p.title});
}

Element App(const Props&) {
    auto [done, setDone] = useState(false);
    useKeyboard([setDone](const KeyEvent& k) {          // сочетания клавиш для всего приложения
        if (k.ctrl && k.key == "z") { setDone(false); return true; }
        return false;
    });
    return h("ul", {}, {
        h(Todo, {.title = "Написать reconciler", .done = done, .onToggle = [setDone, done] { setDone(!done); }}),
    });
}

int main() { mountDom(h(App)); }
```

Для терминала — `#include "reactx/terminal.hpp"` и `TerminalApp().run(h(App))` вместо `mountDom`. Компоненты те же.

## Что внутри

| | |
|---|---|
| **Ядро** | элементы `h()`, фрагменты, ключи; компоненты-функции; props-структуры; reconciler с переиспользованием узлов; пакетные обновления |
| **Хуки** | `useState`, `useEffect`, `useRef`, `useNodeRef`, `useMemo`, `useCallback`, `useContext`, `useReducer`, `useStore`, `useId`, `useTimeout`, `useInterval`, `useKeyboard`, `useDebounce`, `useLocalStorage`, `useWindowSize`, `useTitle`, `memo<C>`, `errorBoundary` |
| **События** | `onClick`, `onInput`, `onChange`, `onKey`, `onSubmit`, `onFocus`, `onBlur`, `onScroll`, `onPointerDown/Move/Up`, `onMouseEnter/Leave` (браузер и терминал); всплытие как в React |
| **Терминал** | ANSI-отрисовка только изменённых строк, Flexbox на Yoga, рамки, цвета, фокус, Unicode/ASCII по локали |
| **Браузер** | WebAssembly + DOM, управляемые поля, SVG, делегирование событий |
| **Компоненты** | `rx::ui`: кнопки, поля, флажки, вкладки, модальные окна, списки — с темой |
| **Приложения** | роутер (History API), `useFetch`, `useWebSocket`, JSON с рефлексией, HTTP-сервер на C++ (с WebSocket), REST API |
| **Библиотеки** | `library/`, подключайте нужные: `reactx::charts` (столбцы, линии, круговые графики — SVG в браузере, символы в терминале), `reactx::i18n` (переводы, множественное число, числа, деньги и даты на 10 языках), `reactx::query` (данные с сервера с общим кэшем, как React Query: повторы, перезагрузка после изменений, оптимистичные обновления), `reactx::markdown` (Markdown как HTML в браузере и с цветами в терминале), `reactx::icons` (51 линейная иконка, SVG в браузере, символы в терминале), `reactx::forms` (правила и схемы проверки для форм и для JSON на сервере), `reactx::calendar`, `reactx::dnd`, `reactx::motion` (выбор даты, перетаскивание в списках, анимации), `reactx::grid` (таблица данных: сортировка, поиск, фильтры, страницы, выбор строк), `reactx::realtime` (живые сообщения в комнатах через WebSocket); для серверов `reactx::api` (JSON API на `HttpServer` с CORS, ограничением частоты, логами и проверкой тела) и `reactx::auth` (хеши паролей, сессии, CSRF); `reactx::log` и `reactx::config` (структурные логи; настройки из аргументов, окружения и JSON-файла), `reactx::db` (встроенное хранилище JSON-документов в одном файле) и `reactx::jobs` (фоновые задачи с повторами, таймерами и расписанием cron) |
| **Инструменты** | CLI `reactx` (`new`, `dev`, `build`, `test`, `add`, `remove`, `update`), модуль `import reactx;`, `reactx/testing.hpp` (`Screen`: `click`, `type`, `press`, `shows`) и `TextRenderer` для тестов |

## Справочник

<details>
<summary><b>Хуки и события</b></summary>

- `useState` — значение или функция-updater; равное значение не вызывает перерисовку (тип без `==`, например `std::vector<MyStruct>`, перерисовывается при каждом set). Лямбда вместо первого значения выполняется один раз, при первой отрисовке: `useState([] { return loadRows(); })` (v1.6.0).
- `useEffect` — без deps (каждый раз), `deps(a, b)` или `deps()` (один раз); может вернуть функцию очистки.
- `useRef`, `useMemo` (пересчёт только при смене deps), `useCallback` (обработчик сохраняет «личность», пока не сменились deps; любая сигнатура — `std::function<void(int)> open = useCallback([setOpen](int id) { setOpen(id); }, deps());` для memo-строки).
- `useReducer(reducer, initial)` → `[state, dispatch]`: состояние, которое меняют действия; берётся самый свежий reducer.
- `useTimeout(fn, std::optional(5s))`, `useInterval(fn, 1s)` — таймеры в потоке интерфейса; `std::nullopt` выключает, размонтирование отменяет.
- `useKeyboard(handler)` — сочетания клавиш для всего приложения, где бы ни был фокус: вызывается раньше `onKey` элемента, `return true` забирает клавишу; пока фокус в поле ввода, клавиши набора текста сюда не приходят.
- `useDebounce(value, 300ms)`, `useLocalStorage("key", default)` (браузер — `localStorage`; нативно — только память, теряется при выходе; третий аргумент — обработчик неудачного сохранения), `useWindowSize()`, `useTitle("Заказы")` (заголовок вкладки браузера, пока компонент смонтирован; у заранее отрисованных страниц он попадает в `<title>`).
- **Общее состояние** (как Zustand): `const auto Cart = createStore<std::vector<Item>>({});`, `Cart.set(v)` / `Cart.update([](auto items) { ...; return items; })` где угодно в потоке интерфейса; `useStore(Cart)` перерисовывает при каждом изменении, `useStore(Cart, [](const auto& c) { return c.size(); })` — только когда меняется выбранная часть.
- `useId()` — id, уникальный в приложении и одинаковый при каждой отрисовке: для `<label for>` и `aria-*`.
- **Границы ошибок**: `errorBoundary([](const RenderError& e) { return h("p", {}, {e.message}); }, {children})` — если дети бросили исключение при отрисовке (в том числе позже, при обновлении состояния), вместо них показывается запасной вариант, а остальное приложение работает; `e.retry()` пробует снова. До этого граница показывает запасной вариант, даже когда меняются параметры её маршрута: на странице маршрута дайте ей путь как ключ, `errorBoundary(fallback, {h(Page)}, router::useLocation())`, и другой адрес начнётся заново. Исключения в обработчиках событий и эффектах не ловятся (как в React).
- **Контекст**: `createContext<T>(default)`, `ctx.provide(value, {children})`, `useContext(ctx)`; при смене значения перерисовываются все читатели, даже сквозь `memo`.
- **Лямбда-компонент**: `const auto Badge = [](const BadgeProps& p) -> Element { ... };` и `h(Badge, {.label = "new"})` — как функция (без захватов: данные — через props).
- `rx::urlEncode(text)` / `rx::urlDecode` — значение для строки запроса: `"/api/logs?q=" + rx::urlEncode(q)`.
- **memo**: `h(memo<Item>, props)` пропускает перерисовку при тех же props. Для props-структуры — её `operator==`; для `Props` — значения через `==`, обработчики равны, только если из одного `useCallback`; элементы с детьми перерисовываются всегда.
- **Батчинг**: `setState` только помечает компонент; перерисовка в `flush()` (сама — после `render`, `dispatch`, ответов `fetch` и таймеров), родители раньше детей.

**События** — пять видов обработчиков: `Callback` (`void()`: `onClick`, `onFocus`, `onBlur`, `onSubmit`), `KeyHandler` (`void(const KeyEvent&)`: `onKey`), `InputHandler` (`void(const std::string&)`: `onInput`, `onChange`; флажок присылает `"true"` / `"false"`, `rx::boolHandler([](bool on) { ... })` делает из этого bool) `ScrollHandler` (`void(const ScrollEvent&)`: `onScroll`, с `nearBottom()` для подгрузки) и `PointerHandler` (`void(const PointerEvent&)`: `onPointerDown`, `onPointerMove`, `onPointerUp` — `x`, `y`, `localX`, `localY`, `button`, `buttons`, `type`; в браузере пиксели, в терминале клетки). `onMouseEnter` / `onMouseLeave` — это `Callback`, они не всплывают. Бэкенд передаёт данные через `Root::dispatch(node, "onKey", KeyEvent{"Enter"})`; если данные не подходят обработчику, `dispatch` вернёт `false`. Обработчики остаются в ядре и в бэкенд не передаются.

</details>

<details>
<summary><b>Терминал</b></summary>

```cpp
#include "reactx/terminal.hpp"

struct AppProps { Callback onQuit{}; };

int main() {
    if (!Terminal::isInteractive()) return 1;
    TerminalApp app;
    app.run(h(App, {.onQuit = [&app] { app.quit(); }}));
}
```

Раскладка — **Flexbox**, её считает [Yoga](https://github.com/facebook/yoga) (движок React Native). Единица — клетка терминала.

```cpp
h("box", {{"flexGrow", 1}, {"justifyContent", "center"}, {"alignItems", "center"}}, {   // центр экрана
    h("box", {{"border", true}, {"title", "Окно"}, {"padding", 1}, {"gap", 1}, {"width", "60%"}}, {
        h("box", {{"direction", "row"}, {"gap", 1}}, {
            h("text", {}, {"Имя:"}),
            h("input", {{"flexGrow", 1}, {"value", name}}),                          // тянется на всю ширину
        }),
        h("box", {{"direction", "row"}, {"justifyContent", "space-between"}}, {
            h("button", {}, {"Отмена"}), h("button", {}, {"OK"}),
        }),
    }),
});
```

| Тег | Что рисует |
|---|---|
| `box` (и любой неизвестный тег) | flex-контейнер, по умолчанию столбец |
| `text` | свой текст; переносится по словам (`wrap=false` — обрезать) |
| `input` | поле ввода: `value`, `placeholder`, курсор `_` в фокусе |
| `button` | `[ label ]` |

**Flex-пропсы** (как в CSS): `direction` (`row`, `column`, `row-reverse`, `column-reverse`), `justifyContent` (`start`, `center`, `end`, `space-between`, `space-around`, `space-evenly`), `alignItems` / `alignSelf` (`start`, `center`, `end`, `stretch`), `flexGrow`, `flexShrink`, `flexBasis`, `flexWrap`, `width` / `height` / `min*` / `max*` (число или `"50%"`), `padding*` и `margin*` (`X`, `Y`, `Left`, …; `margin: "auto"`), `gap` / `rowGap` / `columnGap`, `position: "absolute"` + `top` / `left` / `right` / `bottom` (`"fixed"` — на экране и поверх всего, как `ui::modal` и уведомления), `display: "none"`, `overflow: "hidden"`.

**Прокрутка**: `overflow: "scroll"` делает `box` вертикальным контейнером с прокруткой. В колонке он высотой со свои строки, а если они не помещаются — занимает оставшиеся (и внутри нерастянутого `box` или вкладки), так что список с сервера помещается под заголовком без подсчёта высоты; колёсико мыши над ним и PageUp/PageDown прокручивают его, при перемещении фокуса элемент в фокусе остаётся виден, `ref.scrollIntoView()` показывает любой элемент, рамка показывает положение (`┃`), а `onScroll` получает `ScrollEvent` в строках (`nearBottom(3)` — пора подгрузить). `ui::list({.children = items, .scroll = true})` — список, который прокручивается внутри своей рамки и держит выбранный пункт на виду.

```cpp
h("box", {{"flexGrow", 1}}, {
    h("text", {}, {"Логи"}),
    h("box", {{"overflow", "scroll"}, {"border", true},
              {"onScroll", [loadMore](const ScrollEvent& e) { if (e.nearBottom(3)) loadMore(); }}},
      std::move(lines)),
    h("text", {{"dim", true}}, {"PgUp/PgDn, колёсико"}),
})
```

**Оформление**: `border`, `title`, `color`, `bg`, `bold`, `dim`, `underline`, `focusable`. Цвета: `black red green yellow blue magenta cyan white gray`, `bright-<цвет>`. Рамки — `┌─┐` в UTF-8 и `+-+` в других локалях (по `std::text_encoding`).

**Клавиши**: Tab/↓ и Shift+Tab/↑ — фокус (элемент, который его потерял, получает `onBlur`, новый — `onFocus`); любая клавиша уходит в `onKey` элемента в фокусе и всплывает к родителям; в `input` символы и Backspace меняют `value` через `onInput` (держите `value` в `useState`); Enter/Space — `onClick`; Ctrl+C — выход. Фокус получают `input`, `button` и узлы с `focusable=true`; `trapFocus` не выпускает Tab из окна, `opaque` стирает то, что под коробкой; `arrowKeys=true` (v1.0) отдаёт ↑ ↓ в `onKey` элемента в фокусе вместо перемещения фокуса.

Отличия от браузера: корень занимает весь терминал; `flexShrink` по умолчанию 1 в строках и 0 в столбцах (что не влезло по высоте — обрезается), кнопки не сжимаются; рамка всегда обрезает содержимое.

Демо: `./build/debug/todo_tui`, `./build/debug/ui_demo` (нужен настоящий терминал).

</details>

<details>
<summary><b>Компоненты <code>rx::ui</code></b></summary>

Готовые компоненты ([`reactx/ui.hpp`](include/reactx/ui.hpp)) с темой через контекст — **один и тот же код в терминале и в браузере**: в терминале они рисуются рамками и символами ([`ui_terminal.cpp`](src/ui_terminal.cpp)), в браузере — HTML с классами `rx-*` и CSS, который сам добавляется на страницу ([`ui_web.cpp`](src/ui_web.cpp)).

```cpp
ui::themeProvider(ui::Theme{.accent = "magenta"}, {
    ui::tabs({.tabs = {
        {"Задачи", {
            ui::input({.value = draft, .onChange = setDraftFn, .onSubmit = addFn, .label = "Новая:"}),
            ui::list({.title = "Список", .children = {
                ui::listItem({.label = "Купить молоко", .detail = "сегодня", .onSelect = toggleFn}),
            }}),
            ui::button({.label = "Удалить всё", .onClick = askFn, .variant = ui::Variant::Danger}),
        }},
        {"Настройки", {ui::checkbox({.label = "Тёмная тема", .checked = dark, .onToggle = flipFn})}},
    }}),
    ui::confirm({.title = "Удалить всё?", .open = asking, .danger = true, .onConfirm = clearFn, .onCancel = closeFn}),
    ui::toaster(),  // ui::toast({.text = "Сохранено", .variant = ui::Variant::Success}) из любого обработчика
});
```

| Компонент | Что умеет |
|---|---|
| `button` | `label`, `onClick`, `variant` (`Default`, `Primary`, `Danger`, `Success`, (v1.8) `Warning`), `disabled` (не получает фокус) |
| `input` | `value`, `onChange(text)`, `onSubmit(text)` по Enter, `placeholder`, `label`; Escape очищает; в строке `stack` занимает свободное место; `labelAbove` — подпись на своей строке (поля формы выровнены); клик по подписи ставит фокус в поле; (v1.0) `type`: `ui::InputType::Password` (точки в терминале), `Email`, `Number`, `Search`, `Tel`, `Url` |
| `checkbox` | `label`, `checked`, `onToggle` (Enter / Space), `onChange(bool)` с новым состоянием |
| `tabs` | вкладки `{label, content}`, `initial`; Enter на заголовке открывает вкладку; (v1.1) `active` + `onChange(int)` — открытая вкладка в вашем состоянии (переключение горячей клавишей) |
| `modal` | `title`, `open`, `onClose` (Escape), `width`; закрывает то, что под ним, держит фокус внутри и возвращает его после закрытия |
| `list` / `listItem` | `children` (элементы; `items` — старое имя), рамка с заголовком, `emptyText`, `scroll` (прокрутка внутри вместо роста); пункт: `label`, `detail` справа, `selected` (новый выбранный пункт прокручивается на виду), `onSelect`, `onKey` |
| `select` | `label`, `value`, `options` (`{value, label}`), `onChange(value)`; в браузере нативный `<select>`, в терминале ‹ › со стрелками ← → / Enter или кликом; `labelAbove` |
| `textarea` | `value`, `onChange`, `placeholder`, `label`, `rows`; и в терминале: Enter, ↑ ↓ по строкам, перенос, прокрутка |
| `radioGroup` | `label`, `value`, `options`, `onChange(value)`, `direction` (`Row` — в ряд): все варианты на виду; в браузере нативные radio; в терминале (•), одна остановка Tab, как в браузере, выбор стрелками или кликом |
| `slider` | `label`, `value`, `min`, `max`, `step`, `onChange(int)`, `showValue`, (v1.0) `error`; в браузере ползунок, в терминале ← → / Home / End или клик |
| `progress` | `value` из `max`, `label`, `variant`: полоса с процентами |
| `disabled` | (v0.20) у каждого поля — `input`, `textarea`, `select`, `checkbox`, `radioGroup`, `slider`, как у `button` — есть `.disabled = true`: поле видно, но не редактируется и пропускается Tab |
| `useForm<T>` | значения формы в вашей структуре: `{.initial, .validate (возвращает FormErrors: поле -> сообщение), .onSubmit}` даёт `values`, `set("name", &T::name)` (onChange), `error("name")` (видна после изменения поля или попытки отправить), `submit`, `reset`, `valid()`; у `input`, `select`, `textarea`, `radioGroup` и `checkbox` есть `.error` |
| `table` | колонки, которые выравниваются в обоих бэкендах: `columns` (`title`, `width` в символах, `align`, `sortable`), `rows` (`cells`, `key`, `onSelect`, `selected`), `sortColumn` / `sortDescending` / `onSort` (строки сортируете вы), `emptyText`, `list` (`useVirtualList` для длинных таблиц) |
| `useVirtualList` | хук для списков любой длины: `count`, `rowHeight` (px) / `rowLines` (терминал), `follow` (держать конец на виду), `border`, `onScroll`; строки `first`..`last` рисуете сами и отдаёте в `view(rows)` — существуют только строки на экране |
| `confirm` | `title`, `message`, `open`, `confirmLabel`, `cancelLabel`, `danger`, `onConfirm`, `onCancel` (ещё Escape и клик мимо) — готовое «Удалить?» |
| `toast` / `toaster` | `ui::toast({.text, .variant, .duration})` из любого обработчика или эффекта показывает сообщение в углу, которое исчезает само (`duration = 0` — до клика); один `ui::toaster()` в приложении |
| `tooltip` | `text`, `children`: подсказка, пока указатель над ними (и, в браузере, пока у них фокус) |
| `badge` | (v1.8) `text`, `variant`: маленькая метка — статус, счётчик, тег (в браузере «таблетка», в терминале текст на цвете варианта) |
| `menu` | (v1.8) `label`, `items` (`{label, onSelect, danger, disabled}`), `alignEnd`, `disabled`: кнопка, которая открывает список действий; ↑ ↓, Enter, Escape; в браузере список открывается поверх страницы и закрывается кликом мимо, в терминале — под кнопкой |
| `card` | `title`, `children`: панель с рамкой |
| `stack` | `direction` (`Column`, `Row`), `gap` (клетки / шаги по 8px), `align`, `justify` (`Between`, …), `wrap`, `children`: раскладка без CSS |
| `text` | `text`, `muted`: абзац |

Тема (`ui::Theme`): `accent`, `text`, `muted`, `success`, `warning`, `danger`, `surface`. В браузере тема превращается в CSS-переменные (`--rx-accent`, …); у каждого имени цвета терминала есть светлый и тёмный оттенок (по `prefers-color-scheme` страницы) с контрастом текста 4.5:1 (WCAG AA, Lighthouse), CSS-цвета (`"#ff6600"`) используются как есть. `ui::card({.title, .children, .level = 2})` — уровень заголовка (по умолчанию `<h3>`; 2 для карточек сразу под `<h1>` страницы). Приложение монтируется в `<main id="app">` — главный ориентир страницы; свои стили — по классам `rx-btn`, `rx-btn--primary`, `rx-input`, `rx-tab--active`, `rx-modal__dialog`, `rx-item--selected`. Каждый компонент есть и как функция с `Props`: `h(ui::Button, {{"label", "OK"}})`.

Демо: `./build/debug/ui_demo` (терминал) и `web_ui_demo.html` (браузер).

</details>

<details>
<summary><b>В браузере (WebAssembly)</b></summary>

Бэкенд [`DomRenderer`](include/reactx/dom.hpp) рисует в настоящий DOM: теги — обычный HTML, оформление — обычный CSS. `mountDom(h(App))` монтирует приложение в `<main id="app">` страницы (`<div id="app">` в шаблонах до v0.21).

| Пропс / событие | В браузере |
|---|---|
| `className`, `style` (строка CSS), `htmlFor` | `class`, `style`, `for` |
| `value` | значение поля; поле управляемое — показывает то, что в состоянии |
| `checked`, `disabled`, `selected` | свойства DOM |
| остальное | атрибуты (`true` — есть, `false` — убрать) |
| `onClick`, `onInput(text)`, `onChange`, `onKey(KeyEvent)`, `onSubmit`, `onFocus`, `onBlur` | события; всплывают как в React; `onSubmit` не перезагружает страницу |
| `onScroll(ScrollEvent)` | прокрутка элемента (не всплывает): `top` (он же `scrollTop()`), `scrollHeight`, `clientHeight`, `nearBottom()`; в терминале — у `box` с `overflow: "scroll"`, в строках |
| `svg`, `rect`, `circle`, `path`, `g`, … | SVG в своём пространстве имён; `svg:text`, `svg:a` — для тегов, которые есть и в HTML |
| `data-rx-self` | элемент получает только клики по себе, не по детям (фон окна) |
| `data-rx-trap` | Tab не выходит из элемента; при появлении он забирает фокус, при удалении — возвращает |

**Мышь, касания и перетаскивание.** `onPointerDown` / `onPointerMove` / `onPointerUp` получают `PointerEvent` (`x`, `y` и `localX`, `localY` от угла элемента), `onMouseEnter` / `onMouseLeave` следят за указателем; те же обработчики работают в терминале — там `TerminalApp` включает мышь (клетки вместо пикселей; `app.setMouse(false)` оставляет её терминалу). `{"pointerCapture", true}` после нажатия держит движения и отпускание на элементе, даже за его пределами (слайдеры); без него их получает то, что под указателем (куда бросают). `ref.focus()` переводит фокус клавиатуры из кода, `ref.scrollIntoView()` прокручивает элемент на виду (или `{"scrollIntoView", selected}` на самом элементе, без ref), а у контейнера с прокруткой `ref.scrollMetrics()` / `scrollTo(top)` / `scrollBy(delta)` читают и двигают позицию — чтобы читатель не потерял место, когда сверху приходят старые сообщения, сделайте `scrollBy` на прирост `scrollHeight` (оба бэкенда). Демо-канбан [`examples/kanban.cpp`](examples/kanban.cpp) — один исходник для обоих:

```cpp
h("div", {{"className", "card"}, {"onPointerDown", [setDragging, id](const PointerEvent&) { setDragging(id); }}}, {title}),
// ...её забирает колонка под указателем:
h("div", {{"onMouseEnter", [setOver, col] { setOver(col); }},
          {"onPointerUp", [drop, col](const PointerEvent&) { drop(col); }}}, cards)
```

**Ref и JavaScript.** `useNodeRef()` даёт сам элемент: передайте его как `{"ref", ref}` и пользуйтесь в `useEffect` (он заполнен до эффектов и снова `0`, когда элемент убран; любой `RefHandler` тоже работает — как callback ref). В браузере [`reactx/js.hpp`](include/reactx/js.hpp) превращает его в `emscripten::val`: `rx::domElement(ref).call<void>("focus")` — или отдайте его JavaScript-библиотеке; `rx::jsValue(json)` делает JS-объект из JSON. Линкуйте с `reactx::js` (подключает embind, ~12 КБ JS; приложения без него его не несут). Демо [`examples/web_chart.cpp`](examples/web_chart.cpp) управляет Chart.js из состояния C++:

```cpp
auto canvas = useNodeRef();
auto& chart = useRef(emscripten::val::undefined());
useEffect([canvas, &chart] {
    chart = emscripten::val::global("Chart").new_(domElement(canvas), jsValue(config));
    return [&chart] { chart.call<void>("destroy"); };
}, deps());
return h("canvas", {{"ref", canvas}});
```

**Пререндер.** Перечислите маршруты в `reactx.json` — и страница будет видна до загрузки `.wasm` (а поисковики увидят текст):

```json
"web": { "base": "/", "prerender": ["/", "/docs/faq"] }
```

`reactx build` тогда запускает ту же программу ещё и под Node, где `mountDom` вместо монтирования пишет HTML каждого маршрута в `dist/index.html`, `dist/docs/faq.html`, … (вместе с CSS `rx::ui`); код менять не нужно. В браузере `mountDom` заменяет его живым приложением (гидратации пока нет). Эффекты при пререндере не запускаются, а код до `mountDom` не должен трогать `document` и `window`. Остальные маршруты получают `404.html` / `200.html` — страницу без содержимого: GitHub Pages берёт первую, хостинги, которые переписывают любой путь, стоит направить на `/200.html`; `HttpServer::serveDirectory` отдаёт `/docs/faq` из `docs/faq.html` и в остальных случаях — `200.html`. В основе — `rx::renderToString(h(Home))` ([`reactx/html.hpp`](include/reactx/html.hpp)): HTML компонентов без страницы. Вызывайте его в браузерной сборке или под Node: нативная сборка рисует `ui::` и `router::link` в терминальном виде.

```sh
cmake --preset web && cmake --build --preset web
ctest --preset web                                     # тесты DOM-бэкенда под Node
./build/debug/reactx_serve build/web --port 8090       # http://localhost:8090/
```

Результат — обычные `.html`, `.js`, `.wasm`: их можно выложить на любой статический хостинг.

</details>

<details>
<summary><b>Роутер, данные и API</b></summary>

**Роутер** ([`reactx/router.hpp`](include/reactx/router.hpp)) — как React Router; в браузере через History API (адрес меняется, «назад»/«вперёд» работают, страница не перезагружается), в терминале — история в памяти:

```cpp
router::routes({
    {"/",          h(Home)},
    {"/todos",     h(TodoList)},
    {"/todos/:id", h(TodoPage)},     // router::useParam("id")
    {"*",          h(NotFound)},     // router::useLocation()
});
router::link({.to = "/todos/7", .label = "Открыть"});   // <a href>, Ctrl+клик — новая вкладка
router::navigate("/todos");  router::back();  router::useQuery("show");
router::useParams();      // все параметры маршрута; router::currentPath() — путь с query, не хук
router::href("/todos/7"); // "/ReactX/todos/7" под базовым путём; ссылка на текущий путь получает .activeClassName ("active"); ссылка с query ("/?tag=work") — только пока в query те же значения
```

Вложенные маршруты, guards и редиректы (v0.19): `{"/settings/*", h(Settings)}` совпадает со всем под `/settings`, а `router::routes()` внутри `Settings` разбирают остаток (`{"/profile", h(Profile)}`), пока `Settings` остаётся смонтированным; `{.path = "/admin/*", .element = h(Admin), .allow = isAdmin, .redirect = "/login"}` закрывает маршрут; `router::redirect("/inbox")` сразу уводит дальше; `link({..., .exact = false})` активна и на путях под ней. (v1.0) `router::redirectedFrom()` — откуда guard увёл пользователя (`"/admin/users?page=2"`): страница входа возвращает его туда после входа.

Базовый путь (например `/ReactX/` на GitHub Pages) берётся из `<base href>`; маршруты и ссылки в коде пишутся без него.

**Данные** ([`reactx/fetch.hpp`](include/reactx/fetch.hpp)):

```cpp
auto todos = useFetch("/api/todos");            // заново при смене url; todos.reload()
if (todos.loading) ...; if (!todos.ok()) ... todos.errorText();
if (auto list = todos.tryJson()) for (const auto& t : list->asArray()) ...
fetch({.method = "POST", .url = "/api/todos", .body = json::object({{"title", "Молоко"}}).dump()},
      [](const FetchResponse& r) { ... });

// Заголовки, срок ожидания, заголовки ответа, отмена:
auto me = useFetch({.url = "/api/me", .headers = {{"Authorization", "Bearer " + token}}, .timeout = 5s});
FetchHandle req = fetch({.url = "/api/items", .timeout = 3s}, [](const FetchResponse& r) { r.header("etag"); });
req.cancel();                                    // колбэк не вызовется; браузер прервёт запрос
```

По таймауту приходит ответ со статусом 0 и `error == "timeout after N ms"`. `useFetch` отменяет запрос, который заменяет (новый url, `reload()`), и запрос размонтированного компонента.

В терминальной сборке `fetch` и `useFetch` тоже ходят в сеть (с v0.7): нужен полный URL с `http://`; запрос идёт в своём потоке, ответ приходит в потоке интерфейса на ближайшем `flush()` (`TerminalApp` делает его сам). HTTPS там нет.

`setLocalFetch` — «сервер внутри приложения»: запросы сначала идут в обработчик на C++, сеть не нужна (так работают статические сайты без бэкенда и тесты API).

**Живые данные** ([`reactx/websocket.hpp`](include/reactx/websocket.hpp)): WebSocket вместо опроса — сообщения приходят сразу.

```cpp
auto live = useWebSocket("/ws/chat", {
    .onMessage = [dispatch](const std::string& text) { dispatch(parse(text)); },  // в UI-потоке
});
if (!live.open()) ...live.error;                 // Connecting / Open / Closed
live.send(R"({"text":"привет"})");               // false, если не открыто
```

Подключается при монтировании, закрывается при размонтировании и переподключается после обрыва (с растущей задержкой). В браузере относительный URL становится `ws://`/`wss://` на хосте страницы, а `reactx dev --proxy` пропускает WebSocket; в терминальной сборке нужен `ws://host:port/path`. Только текстовые сообщения.

**Хранилище**: `rx::storageRead(key)` (`std::expected<std::optional<std::string>, std::string>`: нет ключа — `std::nullopt`, ошибка — ошибка), `storageWrite`, `storageRemove` — localStorage в браузере, где запись может не пройти (`QuotaExceededError`, приватный режим). `useLocalStorage("draft", std::string(), onError)` вызывает `onError(причина)`, если сохранить не удалось.

Работа со сторонними бэкендами (например, Python / Flask, Node.js, Go) поддерживается из коробки через `reactx dev --proxy http://127.0.0.1:5000` (проксирует `/api/*` на ваш сервер). Подробнее о связке и текущих ограничениях — в [разделе документации «Бэкенд и Flask»](https://sargisis.github.io/ReactX/#backend?lang=ru).

**Полный стек** — интерфейс и сервер на C++ ([examples/web_app.cpp](examples/web_app.cpp) + [examples/api_server.cpp](examples/api_server.cpp)):

```sh
cmake --build --preset web && cmake --build --preset debug
./build/debug/api_server build/web/app --port 8091 --data todos.json   # http://127.0.0.1:8091/
```

| Запрос | Ответ |
|---|---|
| `GET /api/todos` | список |
| `POST /api/todos` `{"title": "..."}` | 201 + новая задача |
| `GET /api/todos/:id` | задача или 404 |
| `PATCH /api/todos/:id` `{"done": true}` | обновлённая задача |
| `DELETE /api/todos/:id` | 204 |

Ошибки — `{"error": "..."}`. С `--data файл.json` задачи сохраняются на диск атомарно и переживают перезапуск.

</details>

<details>
<summary><b>Сервер на C++</b></summary>

Свой HTTP/1.1-сервер ([`reactx/http.hpp`](include/reactx/http.hpp), POSIX-сокеты, поток на соединение) — для разработки Python и Node не нужны:

```cpp
rx::net::HttpServer server("127.0.0.1", 8090);
server.get("/api/todos/:id", [](const rx::net::Request& req) {
    return rx::net::Response::json(R"({"id": )" + req.pathParam("id") + "}");
});
server.serveDirectory("build/web", /*spaFallback=*/true);
if (auto started = server.tryStart(); !started) std::println("{}", started.error());   // порт занят
server.run();   // до Ctrl+C
```

```sh
./build/debug/reactx_serve [ПАПКА] [--port 8090] [--host 127.0.0.1] [--allow-host ИМЯ] [--spa] [--base /ReactX/] [--not-found 404.html] [--quiet]
```

Отдаёт файлы с правильными типами (`.wasm` → `application/wasm`), не выпускает за пределы папки (`/../секрет` → 403), `--spa` отдаёт `index.html` для путей роутера, `--base` и `--not-found` повторяют GitHub Pages. Это сервер для разработки (`127.0.0.1`), не для открытого интернета: нет HTTPS и keep-alive. Но от того, что может сделать с ним веб-страница или локальный клиент, он защищён:

- Отвечает только на `localhost`, `*.localhost` и IP-адреса: сайт, направивший своё DNS-имя на `127.0.0.1`, получит 403, а не ваши файлы и API (DNS rebinding). Другие имена: `server.allowHosts({"mypc.local", ".example.test"})` (`"*"` — любые), `reactx dev --allow-host ИМЯ`; домен GitHub Codespaces `reactx dev` разрешает сам.
- WebSocket и запросы кроме GET/HEAD/OPTIONS, чей `Origin` — другой сайт, получают 403 (CSRF); страницы с `localhost` на любом порту проходят.
- Файлы с точкой (`/.env`, `/.git/…`; `/.well-known/` отдаётся) и симлинки, ведущие за пределы папки, не отдаются.
- Запрос должен прийти за 30 с (`setRequestTimeout`), не больше 512 соединений сразу (`setMaxConnections`), клиент, переставший читать, отключается через 10 с; управляющие символы в строке запроса и заголовках, тела с `Transfer-Encoding` (501) и тела короче `Content-Length` отклоняются.

**WebSocket**: `server.webSocket(path, {.onOpen, .onMessage, .onClose})`; `server.webSockets(path)` — открытые соединения для рассылки. Обработчики работают в потоке соединения (общие данные — под мьютексом); `ws->send(text)` и `ws->close()` можно вызывать из любого потока.

```cpp
server.webSocket("/ws/chat", {.onMessage = [&server](const rx::net::WebSocketPtr&, const std::string& text) {
    for (const auto& peer : server.webSockets("/ws/chat")) peer->send(text);
}});
```

**Прокси на другой бэкенд** (как `server.proxy` в Vite; WebSocket под префиксом тоже): запросы под префиксом уходят на другой сервер, ответ возвращается как есть — статус, заголовки (в том числе несколько `Set-Cookie`), тело; путь не раскодируется по дороге.

```cpp
server.proxy("/api", *rx::net::parseUpstream("http://127.0.0.1:5000"));   // /api и /api/...
auto reply = rx::net::forward(request, {.host = "127.0.0.1", .port = 5000});   // std::expected<Response, HttpError>
```

```sh
reactx dev --proxy http://127.0.0.1:5000              # /api → Flask на :5000
reactx dev --proxy /graphql=http://127.0.0.1:4000     # свой префикс; --proxy можно повторять
```

Или в `reactx.json`: `"web": {"base": "/", "proxy": {"/api": "http://127.0.0.1:5000"}}`. Только `http://`; бэкенд недоступен — 502 с причиной, не ответил за 30 с — 504.

</details>

<details>
<summary><b>Стандарт C++ и безопасность</b></summary>

**Правило:** берём из стандартной библиотеки всё, что в ней уже есть, и не пишем замен тому, чего нет. Нативная сборка требует **GCC 15** или новее (CLI `reactx` и рефлексия — GCC 16), браузерная — Emscripten 6 (libc++), где C++26-библиотеки пока нет, поэтому общий код использует только то, что есть в обеих.

| Где | Что используем |
|---|---|
| везде | `std::expected`, `std::flat_map`, `std::flat_set`, `std::format` / `std::print`, `std::from_chars` ([`reactx/parse.hpp`](include/reactx/parse.hpp)), `= delete("причина")`, `T...[0]`, `#embed` |
| терминал | `std::inplace_vector<char, 4>` — символ в ячейке без кучи, `std::mdspan` — экран `screen[строка, столбец]`, `std::text_encoding` |
| CLI | `std::generator` — обход файлов, `std::expected`-цепочка для `reactx.json` |
| предусловия | контракты C++26 (`-fcontracts`), `<stacktrace>`, `<debugging>` |
| JSON | рефлексия C++26 `<meta>`: `json::to(структура)`, `json::from<Структура>(json)` |

Пока нет ни в GCC 16, ни в Emscripten: `<hive>`, `<simd>`, `<linalg>`, `<rcu>`, `<hazard_pointer>`.

**JSON для структур через рефлексию** (GCC 16) — поля структуры становятся ключами, типы проверяются, ошибка говорит, где:

```cpp
struct Dependency { std::string git; std::string rev; std::optional<std::string> target; };
struct Manifest { std::string name; std::optional<std::map<std::string, Dependency>> dependencies; };

auto m = rx::json::from<Manifest>(rx::json::parse(text));   // std::expected<Manifest, json::Error>
// ошибка: field "dependencies": "fmt": missing field "rev"
rx::json::Value v = rx::json::to(*m);
```

Поддерживаются `bool`, числа, строки, `std::optional`, последовательности, словари со строковыми ключами и вложенные структуры; поле `template_` читается как ключ `"template"`. Подключается к цели: `target_link_libraries(app PRIVATE reactx::reflection)` (не на всё сразу: GCC 16.0.1 с `-freflection` не читает модуль `import reactx;`). В браузерной сборке рефлексии нет.

- **Hardening** (`REACTX_HARDENING`, включено): выход за границы в `v[i]`, `s[i]`, `front()` пустого контейнера останавливает программу, а не портит память. Действует и на программы, подключившие ReactX.
- **Предусловия** `REACTX_PRE(условие)` ([`reactx/contract.hpp`](include/reactx/contract.hpp)) — для ошибок программиста. На GCC 16 это контракт C++26 `contract_assert`; без контрактов макрос печатает условие, место и стек вызовов.
- **Ошибки как значения** (`std::expected`) там, где сбой — нормальная ситуация: `json::tryParse`, `json::Value::require<T>` (строгое чтение внешних данных), `FetchResponse::tryJson`, `HttpServer::tryStart`, `net::parseRequestHead`, `rx::parseNumber` / `rx::parsePort` вместо `std::stoi`, файлы в CLI.
- **Санитайзеры в CI**: каждый push — все тесты под ASan + UBSan + LeakSanitizer и под ThreadSanitizer.

</details>

<details>
<summary><b>Сборка из исходников</b></summary>

Зависимость одна — [Yoga](https://github.com/facebook/yoga) v3.2.1 (MIT), CMake скачает её один раз на компьютер в `~/.cache/reactx` (`REACTX_CACHE_DIR` — другая папка, `-DREACTX_CACHE_DIR=` — выключить) вместе с релизом ReactX для проекта из `reactx new`, так что следующим проектам сеть не нужна (совсем без интернета: `-DFETCHCONTENT_SOURCE_DIR_YOGA=/путь/к/yoga`).

```sh
cmake --preset debug -DCMAKE_CXX_COMPILER=g++-16   # или release
cmake --build --preset debug
ctest --preset debug -LE slow                       # быстрые тесты; без -LE — ещё и полный прогон CLI
./build/debug/counter                               # и todo, todo_tui, ui_demo
```

С генератором Makefiles модуль отключается сам и всё собирается через заголовки; вручную — `-DREACTX_MODULES=OFF`.

**`import` или `#include`**: `import reactx;` подключает весь публичный API (стандартные заголовки подключайте сами; `import std;` не используется). Заголовки (`reactx/reactx.hpp`) работают так же — модуль ([modules/reactx.cppm](modules/reactx.cppm)) лишь реэкспортирует их. С `-fsanitize=undefined` или `thread` модуль отключается сам (GCC их не переносит).

</details>

<details>
<summary><b>Публикация сайта на GitHub Pages</b></summary>

Сайт собирается и публикуется автоматически ([.github/workflows/pages.yml](.github/workflows/pages.yml)) при каждом push в `main`: когда прошли нативные тесты (GCC 16) и сборка Emscripten с веб-тестами под Node, `build/pages/site` записывается в ветку **`gh-pages`** примерно через две минуты после push (**Settings → Pages → Deploy from a branch → `gh-pages` / `(root)`**); GitHub публикует её ещё через минуту-две. Санитайзеры, анализатор и e2e-проверка CLI идут параллельно. Скомпилированные файлы (ccache) и Emscripten сохраняются между запусками.

Сайт ([examples/site.cpp](examples/site.cpp), [web/site_shell.html](web/site_shell.html)) — на ReactX: главная с живым примером, документация ([examples/site_docs.hpp](examples/site_docs.hpp)) с поиском и оглавлением, демо, `llms.txt`. `404.html` — копия сайта, поэтому прямые ссылки вида `/ReactX/docs/hooks` открываются. Проверить локально как на Pages:

```sh
cmake --preset pages && cmake --build --preset pages
./build/debug/reactx_serve build/pages/site --base /ReactX/ --not-found 404.html   # http://127.0.0.1:8090/ReactX/
```

</details>

<details>
<summary><b>Как это работает</b></summary>

1. `h(...)` строит дерево **элементов** — неизменяемое описание UI.
2. `Root::render` передаёт его в **reconciler** ([src/reconciler.cpp](src/reconciler.cpp)); он хранит дерево **fiber'ов** — смонтированные элементы с состоянием хуков и узлами бэкенда.
3. При перерисовке reconciler сравнивает новые элементы со старыми fiber'ами: совпали тип и ключ (или позиция) — fiber обновляется, бэкенду уходят только изменённые пропсы и текст; не совпали — старый удаляется, новый создаётся.
4. `sync` приводит порядок детей в бэкенде к нужному с минимумом `insertChild` / `removeChild`: узлы на самой длинной возрастающей подпоследовательности старых позиций остаются на месте, остальные вставляются по одному разу.
5. После commit запускаются эффекты; если в них меняется состояние, сразу идёт следующий проход.

| Действие | Операции бэкенда |
|---|---|
| клик `+1` в counter | одна: `text #4 = "Count: 6"` |
| отметить задачу в todo | две: счётчик «N left» и `[x]` |
| поменять местами две строки списка с ключами | две перестановки, ничего не создаётся |
| удалить каждую вторую строку | только `remove`, без перестановок |
| удалить задачу | `remove` одного узла + `destroy` его поддерева |

`./build/release/reactx_bench` меряет ядро на 10 000 строк с ключами: перерисовка без изменений ~8 мс, обмен двух строк ~9 мс, 50 000 строк, смонтированных и удалённых под одним провайдером контекста, — память не растёт.

</details>

<details>
<summary><b>Структура репозитория</b></summary>

```
include/reactx/   публичный API: element, hooks, context, memo, router, fetch, json, http,
                  dom, terminal, ui, dsl, parse, contract, text_renderer
src/              реализация; reconciler.cpp — ядро, utility_hooks.cpp — таймеры, клавиши,
                  размер окна, хранилище; dom.cpp — браузер; terminal*.cpp — терминал
modules/          reactx.cppm — import reactx;
tools/            reactx.cpp — CLI (шаблоны проектов внутри); serve.cpp — reactx_serve
examples/         терминал: counter, todo, todo_tui, ui_demo; браузер: web_counter, web_todo,
                  web_ui_demo; полный стек: web_app + api_server + todo_api.hpp;
                  сайт: site.cpp + site_docs.hpp
web/              HTML-оболочки: shell.html (демо), app_shell.html (web_app), site_shell.html (сайт)
tests/            по файлу на область; test_cli.cpp запускает настоящий CLI;
                  test_dom*.cpp, test_ui_web.cpp, test_web_*.cpp + web/fake_dom.js — браузер под Node
cmake/            ReactXApp.cmake — reactx_add_app(); version.hpp.in
llms.txt          API для AI-помощников, которые пишут приложения на ReactX
AGENTS.md         правила и проверки для тех, кто меняет сам ReactX
```

</details>

<details>
<summary><b>Частые ошибки и что они значат</b></summary>

| Что видите | Почему | Что сделать |
|---|---|---|
| `'router' is not a member of 'rx'` (или `ui`, `fetch`, `json`, `mountDom`, `TerminalApp`, `TextRenderer`) | `reactx/reactx.hpp` — только ядро: элементы, хуки, контекст, memo, store, `Root` | подключите нужную часть: `reactx/router.hpp`, `ui.hpp`, `fetch.hpp`, `json.hpp`, `dom.hpp`, `terminal.hpp`, `text_renderer.hpp`, `http.hpp`, `path.hpp`, `parse.hpp` — или, в нативной сборке, `import reactx;` |
| `missing initializer for member 'CardProps::onClick'` с `-Wextra -Werror` | у поля props нет значения по умолчанию | дайте его каждому полю: `Callback onClick{};`, `std::string title{};` |
| `memo<C>: the props struct needs operator==` | `memo` сравнивает props, а `= default` невозможен, если в структуре есть обработчики (у `std::function` нет `==`) | напишите `operator==` сами и сравнивайте только поля с данными; обработчики делайте через `useCallback`, чтобы они сохраняли идентичность |
| `use of deleted function 'rx::mountDom'` в нативной сборке | `mountDom` есть только в браузере | уберите его под `#ifdef __EMSCRIPTEN__`, иначе — `TerminalApp` (см. «Быстрый старт») |
| длинная ошибка про `TypedComponent` / `h(...)` с лямбдой | лямбда с захватом не может быть компонентом | передайте данные через props; лямбда без захвата или функция работают |
| `no matching function for call to 'println'` | `std::println` объявлен в `<print>` | `#include <print>` |
| `no matching ... PropValue` для `size_t` / `unsigned` в props | props хранят `int64_t`, `double`, `bool`, строки и обработчики | `static_cast<std::int64_t>(n)` |
| при запуске: `component called more hooks than on its previous render` | хук внутри `if` или цикла | вызывайте хуки в начале компонента; элементу списка — свой компонент |
| при запуске: `precondition failed: ... onOwnThread()` | сеттер вызван из другого потока | меняйте состояние только в потоке интерфейса: в обработчиках, эффектах, колбэках `fetch`, `useTimeout` / `useInterval` |
| CMake: `invalid reference: v0.x.y` при скачивании ReactX | `"rev"` в `reactx.json` указывает на несуществующий тег | `reactx update` (или впишите существующий тег из GitHub Releases) |
| тест проходит, но ничего не проверяет | после `setState` вне `dispatch` дерево ещё не перерисовано | вызовите `root.flush()` перед `r.toString()` |

</details>

<details>
<summary><b>Ограничения сейчас</b></summary>

- Числа вроде `size_t` в props нужно явно приводить к `int64_t`.
- В тестах после `setState` вне `dispatch` нужно самому вызвать `root.flush()` (в браузере и `TerminalApp` это происходит само).
- Терминал: прокрутка только вертикальная (`overflow: "scroll"`), в остальных местах что не влезло — обрезается; только POSIX (Linux/macOS).
- `rx::ui`: переключение вкладок стрелками и выбор «по фокусу» пока не сделаны.
- Браузер: `import reactx;` в веб-сборке выключен; пока нет колёсика и двойного клика; `onScroll` — только у элемента с прокруткой; у `renderToString` нет гидратации (приложение заменяет пререндер).
- `useFetch` / `fetch` в терминальной сборке: только `http://` и полный URL (`http://127.0.0.1:8090/api/todos`), без HTTPS. Server-Sent Events пока нет (WebSocket есть: `useWebSocket`); отменённый запрос в терминальной сборке дорабатывает в своём потоке (его ответ отбрасывается).
- Рефлексия (`json::to` / `from`) — только в нативной сборке и с GCC 16; так же и CLI `reactx` (он собирается с рефлексией). С GCC 15 собирается всё остальное.
- `memo` не сравнивает детей; хуки нельзя вызывать в цикле с разным числом итераций (как в React) — для элементов списка нужен отдельный компонент.

</details>

## План

- [x] Ядро, хуки, reconciler с ключами, абстрактный бэкенд и `TextRenderer`
- [x] Терминал: ANSI, Flexbox на Yoga, фокус и клавиатура; `rx::ui` с темой
- [x] Браузер: WebAssembly + DOM, роутер, `useFetch`, JSON, HTTP-сервер и REST API на C++
- [x] Сайт с документацией на GitHub Pages; CLI `reactx` (`new`, `dev`, `build`, `add`, `remove`, `update`)
- [x] v0.2–0.4: C++26, контракты, рефлексия, props-структуры, санитайзеры в CI, DSL `tag::div`
- [x] `llms.txt` и `AGENTS.md` для AI-помощников
- [x] v0.5: `useKeyboard`, `useReducer`, таймеры, события фокуса и прокрутки, SVG
- [x] v0.8: −28% памяти, фаззинг и статический анализ в CI, SECURITY.md
- [x] v0.7: `errorBoundary`, `createStore` / `useStore`, `useId`, сеть в терминале, быстрее ядро
- [x] v0.6: готовый `reactx` в GitHub Releases, Docker-образ и devcontainer; `reactx dev --proxy`
- [x] Самообновление `reactx`
- [x] Свои библиотеки для фронтенда и для работы с C++ (`library/`: их 17)
- [ ] Позже — окна на рабочем столе: SDL3 + Skia/ThorVG

## Для AI-помощников

[llms.txt](llms.txt) — API, полные программы и частые ошибки для тех, кто пишет приложения на ReactX (опубликован на сайте: https://sargisis.github.io/ReactX/llms.txt). [AGENTS.md](AGENTS.md) — правила и проверки для тех, кто меняет сам ReactX. `reactx new` кладёт в каждый проект свой `AGENTS.md`.

## Безопасность

Нашли уязвимость — сообщите приватно, не в публичном issue: [SECURITY.md](SECURITY.md). Там же — что считается уязвимостью и как ReactX проверяется (санитайзеры, фаззинг, статический анализ на каждый push).

## Лицензия

ReactX распространяется **на ваш выбор** на условиях одной из двух лицензий:

- [Apache License 2.0](LICENSE-APACHE)
- [MIT](LICENSE-MIT)

Если вы присылаете изменения в ReactX (pull request), вы соглашаетесь, что они распространяются на тех же условиях — под обеими лицензиями, без дополнительных требований.

**Стабильность API.** Публичный API — то, что объявлено в `include/reactx/` вне пространств `detail`, команды и опции CLI `reactx`, `reactx.json` и CMake-функции и цели (`reactx_add_app`, `reactx::reactx`, `reactx::testing`, ...). С 1.0 он меняется только в MAJOR-релизах. Имена никогда не переименовываются на месте: добавляется лучшее имя, а старое помечается устаревшим (в комментарии в коде, в документации и в разделе CHANGELOG «Устарело») и работает до 2.0. Тест `reactx_api_check` сверяет публичные заголовки со снимком (`api/reactx.api`), так что ни одно изменение не пройдёт незамеченным. Устарели пока: `ui::ListProps::items` (используйте `.children`) и `ui::RadioGroupProps::row` (используйте `.direction = ui::Direction::Row`). Рефлексия C++26 остаётся опциональной (`reactx::reflection`, нативные сборки) и вне этого обещания, пока компиляторы о ней не договорятся. Библиотеки в `library/` (`reactx::charts`, `reactx::i18n`, `reactx::query`, `reactx::markdown`, `reactx::icons`, `reactx::forms`, `reactx::api`, `reactx::auth`, `reactx::log`, `reactx::config`, `reactx::calendar`, `reactx::dnd`, `reactx::motion`, `reactx::grid`, `reactx::realtime`, `reactx::db`, `reactx::jobs`) — предварительная версия: их API ещё может меняться в MINOR-релизе (с записью в CHANGELOG), пока его не объявят стабильным.

---

<div align="center">

Версии по [SemVer](https://semver.org/lang/ru/) (`vX.Y.Z`), номер — в `project(ReactX VERSION ...)` и `rx::version()` · [CHANGELOG](CHANGELOG.ru.md) · [Сайт](https://sargisis.github.io/ReactX/)

</div>
