# C++20 floor and cuts: design

Date: 2026-11-21. Supersedes the parts of `2026-11-04-cp-library-design.md` named below.

## Intent

cp is a contest toolkit: fast I/O plus what contestants want and their judge's standard library does not give them
(today `modint`, `inplace_vector`; next graphs, trees, strings, combinatorics). It is not a backport library and
not a renamed standard library.

## Rules

1. **C++20 is the floor [owner].** C++23 and C++26 facilities may be used behind `__cpp_lib_*` checks.
2. **No wrappers or renames of std [owner].** If std has it at the floor, solutions and cp call std's (`std::popcount`,
   `std::span`, `std::midpoint`). cp does not re-export, rename or backport it.
3. **Backport only what judges lack and contestants want [owner]**, under std's name and behaviour, as
   `using std::x;` once the standard has it: `inplace_vector` (C++26). Nothing is backported for completeness.
4. **cp's own facilities have one API in every standard** (no type that changes members with `-std`).
5. A maybe-absent reference in a public API is `util::optional_ref<T>`; an always-present one is `T&` [my call:
   `optional_ref`, not `optional`, because `std::optional` exists and a second `optional` is ambiguous under
   `using namespace std; using namespace cp::util;`].

## What stays, goes, changes

| Header | Fate | Detail |
|---|---|---|
| `io/*` | stays | Core. Changes in §Dumper and §read. |
| `num/modint.hpp` | stays | `widen_t` and `mul_wide` replaced by `unsigned __int128` / `__int128`; `detail::cmp_less` by `std::cmp_less`. |
| `num/int128.hpp` | stays | `i128`, `u128`. |
| `num/consts.hpp` | shrinks | Keeps `tau`, `inf`, `mod998`, `mod1e9_7`, `mod1e9_9`, `mersenne61`, `ntt_root`. Cuts the 26 `std::numbers` re-exports (`pi`, `e`, … and `_v`). |
| `num/arith.hpp` | **cut** | `midpoint` is std; saturating functions are rare in contests. |
| `num/cmp.hpp` | **cut** | `std::cmp_less`… and `std::in_range` cover contest use; the orderings are std's. |
| `num/wide.hpp` | **cut** | `add_wide`/`sub_wide`/`mul_wide`/`widen_t`: contestants write `__int128`; modint no longer needs them. |
| `detail/double_int.hpp` | **cut** [owner] | With it `bits` has no internal users left. |
| `bits/bits.hpp` | **cut** | All std `<bit>`; verified that GCC, Clang and MinGW accept `unsigned __int128` at `-std=c++20 -pedantic`. Internal uses (`format.hpp:51`) call `std::bit_width`. |
| `ds/static_vector.hpp` | **renamed** `ds/inplace_vector.hpp`, `cp::ds::inplace_vector` | `using std::inplace_vector;` when `__cpp_lib_inplace_vector >= 202603L`, else the backport. `try_*_back` return `util::optional_ref<T>`. |
| `ds/span.hpp`, `ds/ssize.hpp` | **cut** | std. |
| `views/views.hpp` | **cut** | std. |
| `traits/traits.hpp` | **cut** | io's detection (`is_detected_v`, `detected_t`, `is_specialization_of_v`) becomes `requires` expressions and concepts in `detail`; `is_integer_v`, `digits_v`, `width_v`, `unsigned_of_t` move to `detail`. |
| `detail/range.hpp` | shrinks | The C++17 stand-ins go; io uses `std::ranges` concepts directly. |
| `debug/source_location.hpp` | **cut** | `std::source_location`. |
| `debug/unreachable.hpp` | **cut** | Unused inside cp; `std::unreachable` (C++23) or `__builtin_unreachable`. |
| `debug/check.hpp` | stays | Checks off: `CP_CHECK(...)` is `static_cast<void>(0)` (done). |
| `sys/cpu.hpp` | **cut** | No references (clangd). |
| `sys/input_source.hpp`, `sys/output_sink.hpp` | stay | io's plumbing. |
| `util/result.hpp` | changes | One implementation in every standard: cp's own class with the C++17 `std::optional`-shaped interface plus `error()`; the C++23 `std::expected` base and its monadic members go. |
| `util/optional_ref.hpp` | **new** | Moved from `static_vector.hpp`. `std::optional<T&>` when `__cpp_lib_optional >= 202506L`, else the backport; its `T&` constructor becomes implicit, as std's is. |
| `aliases/aliases.hpp` | stays | Opt-in `i64`… and literals. |

Every `// cp:since c++20` branch (39) loses its C++17 side; the 11 `c++23` and 11 `c++26` branches stay.

## Dumper [owner, decided in conversation]

`cp::io::dumper` in `io/dump.hpp`, replacing the function `io::dump`:

- `template <class... Options> requires (!std::same_as<std::remove_cvref_t<Options>, dumper> && ...) explicit
  dumper(Options&&...)`: starts at `io::err` and the dump style; a `writer&` option sets the stream, a formatter
  option is applied on top of the style. Copy and move stay defaulted (non-owning stream, style by value).
- `stream()` / `stream(writer&)` and `style()` / `style(formatter)` / `style(output_settings)`: get, and set
  returning the old value (the `tie` convention).
- `here(std::source_location loc = std::source_location::current()) -> dumper&`: the next `dump` starts with
  `[file:line]`.
- `names(std::string_view) -> dumper&`: keys for the next `dump`.
- `dump(T const&... values)`: writes the values in the style (formatters as in `writeln`), each as `key = value`
  when it has a key, then `\n`; clears the location and keys.
- Private member functions: `m_option` (two overloads), `m_dump_style`, `m_next_name`.
- `inline dumper dump;` and `CP_DUMP(...)` = `::cp::io::dump.here().names(#__VA_ARGS__).dump(__VA_ARGS__)` under
  `CP_CHECKS`, else `static_cast<void>(0)`.
- Key rules, documented in the guide: one entry per argument, formatters included; entries split at commas
  outside `()`, `[]`, `{}` and `"…"`; one space after a comma dropped; `_` or a missing entry means no key;
  formatters ignore their entry; extra entries are ignored.

## read [owner]

`detail/located_arg.hpp` and `read_op` are deleted; `io::read`/`io::readln` have one overload each for every build.
A bad token under `CP_CHECKS` reports `cp::io::read: input line 2: invalid token "x"` without the caller's line.
The value form `read<T>()` keeps the caller's line (a plain default argument). The variable and const checks stay
as `static_assert`s in `read`.

## reader tie

`reader(int fd = 0, std::size_t capacity = …, util::optional_ref<writer> tie = {})`, `tie() ->
util::optional_ref<writer>`, `tie(util::optional_ref<writer>) -> util::optional_ref<writer>`; `io::in` ties
`io::out`; `tie({})` unties.

## Tooling and docs

- `xmake.lua`: `--cxxstd` values `20`, `23`, `26` (default `23`); `xmake matrix --stds` default `20,23,26`; CI the
  same; Doxyfile documents the C++20 branches.
- Guides for cut modules (`bits`, `views`, `traits`, `sys`, the cut parts of `num`/`ds`/`debug`) are deleted or
  shortened; README, getting-started and the module list say C++20.
- Tests and benchmarks of cut code are deleted (`test_bits`, `test_wide`, `test_span_ranges`, `test_arith`,
  `bench_wide`; the cut parts of `test_int128`, `test_both_namespaces`, `test_aliases`).
- The bundler keeps resolving the `c++23`/`c++26` branches; its C++17 handling is removed.

## Order and checks

Each step ends with `xmake matrix` (gcc, clang, mingw × 20, 23, 26, bundles) and `xmake docs --check` green.

1. Floor: build options, matrix, CI, Doxyfile; delete the 39 C++17 branches.
2. Cuts: the headers marked **cut**, their tests, benchmarks, guide pages; internals moved to std or `detail`.
3. Reshapes: `inplace_vector`, `util::optional_ref`, reader tie, single `result`.
4. Dumper, `CP_DUMP`, `located_arg` removal, `read`; `test_debug` and the debugging guide.
5. Docs and the old spec's superseded sections marked.

## Deferred

- clang-tidy decisions (the C++17-motivated disables lose their reason at a C++20 floor).
- The bloat audit of what remains.
- New modules: graphs, segment and Fenwick trees, sparse table, strings, combinatorics, NTT.
