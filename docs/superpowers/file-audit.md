# File audit

One entry per file. Work file by file: read the whole file, write every issue here, fix them, verify, mark the file
`done`. Never mark a file without reading all of it. Decisions live in `decisions.md`.

Status: `todo` (not read in full yet; issues listed are what is already known), `audited` (read in full, issues
complete), `fixing`, `done`.

## How a file is audited [owner, 2026-11-21]

Use the `auditing-code-quality` skill; metric limits from `calibrating-code-metrics`. cp specifics:

- Metric alarms: cognitive complexity 25, function length 60 lines (references' p99: {fmt}, Abseil, LLVM ADT).
- Checks: `getDiagnostics` on the file, then `clang-tidy -p . --header-filter='include/cp/<path>\.hpp'
  build/.gens/headers/linux/x86_64/debug/headers/cp_<path>.cpp` (needs `xmake f --tests=y`).
- Hot files (io, modint, ds): `xmake bench` against the baseline for every change.

## include/cp

| File | Status | Issues |
|---|---|---|
| `all.hpp` | todo | Include the kept modules only; `CP_MAIN` and the three `using namespace` lines stay [owner]. |
| `config.hpp` | done | Compiler checks + `CP_DEBUG` (was `CP_CHECKS`). Deleted `CP_OS_*` (→ `_WIN32`), `CP_ARCH_*`, `CP_HAS_*`, `CP_TARGET`, `CP_NOINLINE` (→ `[[gnu::noinline]]`), `CP_LIKELY`/`CP_UNLIKELY` (→ `[[likely]]`/`[[unlikely]]`; benchmarked: no difference). Matrix not rerun: the `tests` group has pre-existing broken targets. |
| `aliases/aliases.hpp` | done | Absorbed `num/int128.hpp`: `i128`/`u128` defined here. Docs, guide page, example and test (literal parsing only) updated. The shorthands sit in one `NOLINTBEGIN/END(readability-identifier-naming)`. |
| `debug/check.hpp` | done | The one check, for solutions and cp: `CP_CHECK` → `detail::check` → `detail::check_failed`, which writes `file:line: function: check failed: cond` with `std::fwrite` to `stderr` and aborts; no io include (it made a cycle with every io header that checks). `io::out`'s unflushed output is lost on a failure [owner]. Off form type-checks the condition without evaluating it (`sizeof`). `detail::location_text(loc)` (`main.cpp:12`) is for CP_DUMP too. Deleted: `debug::check`, `report_failure`, the `cp::debug` namespace. Test: `test_debug` cut to the check (the dump cases go to the dump unit). |
| `debug/debug.hpp` | done | Deleted (only `check.hpp` was left). Users: `all.hpp`, `examples/debugging.cpp`. |
| `debug/source_location.hpp` | done | Deleted: `std::source_location`. Users: `io.hpp`, `dump.hpp`, `located_arg.hpp`. |
| `detail/integer.hpp` | todo | To be dissolved: literals → `aliases` on top of `io::detail::parse_int` (constexpr); `unsigned_abs` → `modint`'s unit (format no longer uses it); its `digit_value` copy goes with it. |
| `detail/located_arg.hpp` | todo | Delete with the `read`/dumper change. |
| `detail/precondition.hpp` | done | Deleted: every call becomes `CP_CHECK(cond)`. Users, each fixed in its unit: `parse`, `format`, `modint`, `static_vector`, `dump` (`file_line` → `detail::location_text`), `io.hpp` (`report_failure` → `detail::check_failed`). |
| `detail/range.hpp` | todo | The pre-C++20 branch of the traits block (detection idiom) deleted; the remaining C++17 stand-ins: use `std::ranges` directly; delete what is left unused. |
| `ds/ds.hpp` | todo | Umbrella: rename to `inplace_vector`. |
| `ds/static_vector.hpp` | todo | Rename file and type to `inplace_vector`; cut to the contest subset (no `try_*`, no `optional_ref`); drop the C++17 branches. |
| `io/aggregate.hpp` | todo | Dump only. `with_fields` over the limits (complexity 33). C++26 branches stay. |
| `io/codec.hpp` | todo | Broken: the detection idiom is deleted. `has_read_hook_v`/`has_write_hook_v`/`is_tuple_like_v` → `requires` expressions; `read_hook_t`/`write_hook_t`/`tuple_size_t` then unused (exact code proposed 2026-11-23); `io_kind_of` takes a read/write/dump direction (structs: dump only). |
| `io/dump.hpp` | fixing | Half-edited: holds the `dump_at` draft. Rewrite as the decided `dumper`. |
| `io/field_names.hpp` | todo | Dump only. One C++17 branch. |
| `io/format.hpp` | done | Rewritten: `format_int(first, value)`, base 10 only; constrained `write_digits` overloads: jeaiii up to 2^32, SSE2 above (padded re-read, measured), `std::to_chars` without SSE2 and above 64 bits. `-O2` GCC vs `std::to_chars`: 261/166, 628/315, 100/67, 187/68 M/s (see decisions.md). Magic numbers named (`k_base`, `k_1e2`…`k_1e8`, the fixed-point bit counts with why), overloads chosen by `numeric_limits<…>::digits` (`aliases::u128` for the widest), `alignas(__m128i)`; constants only, so the code is unchanged. |
| `io/io.hpp` | todo | `detail::is_variable` → `std::is_lvalue_reference` done. `located_arg` overloads of `read`/`readln` → one overload each; `io.hpp:19` mentions `tie(nullptr)`; doc mentions `io::dump`. |
| `io/options.hpp` | todo | Public formatters: iostream equivalents + `arg_sep`, `range_sep`; brackets/quotes/field names → dump's style; `wrap` and `field_sep` formatters deleted. Short names clash with user globals when `cp::io` is opened (backlog). |
| `io/parse.hpp` | done | Rewritten: `digit_value`, `parse_int` (`std::integral`, one loop for bases 2–36, overflow checked per digit on the magnitude, branch-free sign, `always_inline`), `parse_float` (`std::from_chars`, leading `+`). `std::errc` errors; a failure changes nothing. `is_space`/`token_end` move to the reader. `bench_parse` at `-O2` vs `std::from_chars`, millions/s: whitespace 202/328/86/107 vs 94/188/50/44 (typical/small/mixed/full int64), comma 88/248/52/44 vs 94/186/48/41, floats 75/35 vs 58/31. `digit_value` names its constants (`k_decimal_digits`, `k_letters`, the case bit `'a' - 'A'`). |
| `io/reader.hpp` | todo | Broken: `input_source.hpp` deleted. Opens input through `sys::os` (map if regular, supported and input left, else stream), `std::visit` dispatch; owns the read buffer and its '\0' (was `make_input_buffer`/`input_padding`). `is_variable` → `std::is_lvalue_reference` done. Uses `detail::parse_status`, `detail::token_end` and `detail::parse_*`: update to `io::detail` and `std::errc`. Tie → `util::option<writer&>`; struct reading deleted; `m_active` not restored if a `cp_read` hook throws (backlog). |
| `io/streams.hpp` | todo | `in`/`out`/`err` → functions returning function-local statics [owner]; `bench_io` before/after. `io::in` construction with `&out` → `out`. Bare descriptors `0`/`1`/`2` → `STDIN_FILENO`/`STDOUT_FILENO`/`STDERR_FILENO` (`<unistd.h>`, MinGW included). |
| `io/writer.hpp` | audited | Broken: `output_sink.hpp` deleted → `os::File::write` in a loop. Wrapping deleted (`m_flat`, `m_capture`, `m_base`, `m_usable_capacity`, `m_indent`). Five jobs in one class: buffering, the formatter-sequence loop (also in reader, io.hpp, dump), value formatting (padding/sign/escaping → format.hpp), composite layout; split by job. Names judged at the call site (`m_start`, `m_active`, `m_put_bracket`, `m_put_n`, …). `m_write_sep_item`'s `sep` is always `arg_sep`. `stream_access::write` unused. Tidy: 2× `return void_call()`, nested ternary, `m_write_value` complexity 39. Stale `NOLINT` (owning-memory is off). Hook exceptions leave `m_active` wrong (owner to decide). Broken by format: `format_float`/`max_float_chars` are gone, so call `std::to_chars` and flush and retry on `value_too_large`; bases other than 10 call `std::to_chars`; reserve `digits10 + 2` in place of `max_decimal_chars_v`; `format_int` is in `io::detail`. |
| `num/consts.hpp` | todo | Delete. |
| `num/int128.hpp` | done | Deleted (moved into aliases). |
| `num/modint.hpp` | todo | Convoluted: modulus policy base class, `barrett` struct, `if_operands`, `m_raw`/`m_add`/`m_sub`. Readability rewrite first. Broken: uses `num::i128`/`u128` and `num/int128.hpp` (→ `aliases`). |
| `num/num.hpp` | todo | Broken: includes the deleted `num/int128.hpp`. |
| `sys/input_source.hpp`, `sys/output_sink.hpp` | done | Deleted: replaced by `sys/os` (see decisions.md). Users left broken: `io/reader.hpp`, `io/writer.hpp`, `bench/bench_io.cpp`. |
| `sys/os/error.hpp` | done | `os::last_error()`: `errno` / `GetLastError()` as `std::error_code` (`system_category`). |
| `sys/os/file.hpp` | done | `os::File` (borrowed handle, move-only), `FileType`, `Metadata`, `metadata`, `position`, `read`, `write`, `native_handle`. Two inline suppressions with reasons: `make-member-function-const` on `read`/`write`; `readability-trailing-comma` on `LARGE_INTEGER {}` (clang-tidy 23 false positive, reproduced: an empty temporary whose first member is a struct, followed by another argument). |
| `sys/os/mmap.hpp` | done | `os::MMap`: reserve file + one page, map the file over it (`MAP_FIXED`; Windows placeholders via `VirtualAlloc2`/`MapViewOfFile3` looked up at run time, view size 0 because Windows refuses a view past the file's end — found under Wine). Rule of zero through `unique_ptr<char, Unmapper>`. `m_map` defined once per platform (function-size alarm). Real Windows still to be confirmed by CI. |
| `sys/os/windows.hpp` | done | The one `<windows.h>` include, with `NOMINMAX`/`WIN32_LEAN_AND_MEAN`. |
| `sys/os/os.hpp`, `sys/sys.hpp` | done | Umbrellas; namespace docs for `cp::sys`, `cp::sys::os`. No `config.hpp` in `sys/os`. |
| `traits/traits.hpp` | todo | Delete; what io needs moves to `detail` as concepts. Already deleted: detection idiom (`is_detected(_v)`, `detected_t`, `nonesuch`, `detector`) and `unsigned_of(_t)`. Users left broken: `io/codec.hpp`, `examples/traits.cpp`, `tests/test_both_namespaces.cpp`, `docs/guide/traits.md`. |
| `util/result.hpp` | done | Rewritten (567 → ~350 lines), one implementation, no `std::expected` branch. Rust's names [owner, 2026-11-29]: `Result`, `Err(e)` is the error, a plain value converts in (`success` deleted, no `Ok`); `is_ok`/`is_err`, `unwrap`/`unwrap_err` (checked by `CP_CHECK`), `unwrap_or(U&&)`, `*`, `->`; `[[nodiscard]]` on the queries and accessors, not on the class (`io::read(x);`). As efficient and general as `std::expected` [owner]: forwarding constructors (`explicit(!convertible)`, fenced against `Result` and `Err`), `std::in_place`, `in_place_err` (std's `unexpect`; that name clashes under `using namespace std`), `emplace`, `==` (result, value, `Err`), `swap`, `std::hash`; storage `std::variant<T, E>` / `std::optional<E>` for `void`. `Err`'s deduction guide is required (its constructor cannot deduce `E`). Three `NOLINT(bugprone-unchecked-optional-access)` after `CP_CHECK` (the analysis cannot see the abort). Users left for their units: `io.hpp` (`util::failure`, `r.error()`), `reader.hpp` (`util::result`, `util::failure`), `examples/io_errors.cpp`, `tests/test_io.cpp`, `tests/test_io_stream.cpp`, `tests/test_both_namespaces.cpp`, `docs/guide/io.md`, `language-levels.md`, `debugging.md` (`error()`, `has_value()`, `value_or()`, `success`). |
| `util/util.hpp` | done | Umbrella: `option.hpp`, `result.hpp`. |
| `util/option.hpp` | done | New. Rust's names [owner, 2026-11-29]: `Option`, `None`, `is_some`/`is_none`, `unwrap` (checked by `CP_CHECK`), `unwrap_or`, `*`, `->`; `Option<T&>` holds a pointer; the value case stores a `std::optional`. No `expect` [owner]. As efficient and general as `std::optional` for any `T` [owner]: forwarding constructor (`explicit(!convertible)`, fenced only against `Option` itself; `none_t`/`in_place_t` fences proven redundant), `std::in_place`, `emplace`, `unwrap_or(U&&)`, `==` (option, `None`, value: std::optional's own `==`), `swap`, `std::hash` — all delegating to `std::optional`. `[[nodiscard]]` on queries and `unwrap`; three `NOLINT(bugprone-unchecked-optional-access)` after `CP_CHECK`. Unused `config.hpp` include dropped. `detail::is_option` → `is_option_v` (and `is_result_v`, `is_err_v` in result.hpp) for the `_v` naming rule. |

## tests, examples, bench

| File | Status | Issues |
|---|---|---|
| `tests/test_both_namespaces.cpp` | todo | Uses cut names (`cmp`, `*_sat`, `midpoint`, `widen_t`, `mul_wide`, `bits`, `views`, `span`, `traits`, `cpu_supports`, `dump`). |
| `tests/test_debug.cpp` | todo | Moves to `CP_DUMP`/`dumper`; the wrapped-call line test. Fails on MinGW (wine, all three standards): `stderr` is in text mode, so the child's `\n` arrives as `\r\n` and the search for `"…== 3\n"` misses; the message itself is right. |
| `tests/test_aliases.cpp` | todo | Check for cut names. |
| `tests/test_option.cpp`, `tests/test_result.cpp` | done | Fresh, 5 cases each; follow the `Option`/`Result`/`Err`/`None` names; helper `Pinned`. |
| `examples/util.cpp`, `docs/guide/util.md` | done | `Option` and `Result` together; the guide embeds the example verbatim. `auto main() -> int`, `std::ssize`. Builds once `io.hpp` is fixed. |
| `tests/test_io*.cpp`, `test_modint.cpp`, `test_static_vector.cpp` | todo | Follow the renames; `test_io_parse` backport types removed. Broken: `test_io_parse`, `test_io_stream`, `test_modint` and `bench_modint` use `cp::num::i128`/`u128` or `num/int128.hpp` (→ `cp::aliases`). Keep only tests of risky behaviour [owner]. |
| `tests/test_io_parse.cpp` | done | Fresh: 8 cases. The old `[format]` cases (fixed float output, `count_digits`) go to the format unit's tests. |
| `tests/test_io_format.cpp` | done | Fresh: limits of every type, digit-count boundaries, random values vs `std::to_chars`, round trip through `parse_int`, exact-size buffers under ASan; 9 matrix cells pass. The old `count_digits` test is dropped (the function is gone); the old fixed-float test moves to the writer unit. |
| `tests/test_sys_os.cpp` | done | New, 8 cases, Linux and Wine: metadata (file vs pipe), position, read on a pipe (what has arrived, then 0), read error, write partial count, write error, mapping '\0' at sizes 1, page−1, page, page+1, mapping from offset page+5. Replaces `test_io_source.cpp` (deleted). |
| `tests/fd_helpers.hpp` | todo | Own `write_all` over `write`/`_write` (no cp dependency) done; rest unaudited. |
| `tests/lifetime.hpp` | todo | |
| `examples/num.cpp` | todo | Uses `mul_wide`, `widen_t`, `add_sat`, `cmp`, `fits`, `midpoint`: rewrite. |
| `examples/traits.cpp`, `examples/sys.cpp` | todo | Their modules are cut: delete, with the guide blocks. |
| `examples/debugging.cpp` | todo | `io::dump` → `CP_DUMP`. |
| other `examples/*.cpp` | todo | Check for cut names. |
| `bench/*` | todo | Bench targets now build at `-O2` (`set_optimize("faster")`), as judges compile: numbers recorded before 2026-11-25 (sentinel, modint, read forms) were `-O3`. `bench_modint` follows modint. `bench_io` broken (`input_padding`; `cp::detail::format_int` is now `cp::io::detail::format_int`). |
| `bench/bench_format.cpp` | done | cp's `format_int` against `std::to_chars`, four kinds, 2^20 numbers, output checked against std's text. |
| `bench/bench_parse.cpp` | done | cp's parsers against `std::from_chars`, whitespace and comma input; Google Benchmark registration (`BENCHMARK_TEMPLATE`, `DenseRange`, `SetLabel`). |
| `bench/bench_read_forms.cpp` | done | Deleted: answered which `read` forms cost what (numbers, at `-O3`, in decisions.md). |
| `bench/bench_sentinel.cpp` | todo | Temporary sentinel/mapping benchmark (results in decisions.md); uses the deleted `input_source.hpp`. Delete or keep: owner. |

## tools, config, docs

| File | Status | Issues |
|---|---|---|
| `tools/xmake/modules/bundler.lua` | todo | 8 AST dumps per bundle (~0.7 s each): merge prune and shake, PCH for std headers (proposed). |
| `tools/xmake/plugins/*` | todo | Readability pass. |
| `xmake.lua` | todo | Floor done. Library warnings (OrderBook's set) open. |
| `.clang-format`, `.clang-tidy`, `.clangd`, `tests/.clang-tidy`, `bench/.clang-tidy` | done | Rebuilt [owner, 2026-11-29]: the master copy, mirrored to dev-config (README updated) and HFT/OrderBook; every check and option measured, defaults and story comments removed (decisions.md, **Tool configs**). `.clang-format` formats every file identically to before (`IncludeIsMainRegex` dropped, `*MinDigitsInsert` names). OrderBook's code is not yet checked against the new checks. |
| `examples/.clang-tidy` | done | cp-only: `using namespace` and external linkage are how a one-file solution is written; `misc-const-correctness` off. |
| `.vscode/settings.json`, `.vscode/extensions.json`, `.editorconfig` | done | Shared with dev-config (master) and OrderBook [owner, 2026-11-29]: defaults, CMake settings, `*.hpp` association and editorconfig duplicates removed; from OrderBook: YAML for the clang configs, `files.watcherExclude`, `xmake.runMode: buildRun`, `--log=error`, editorconfig and luahelper recommended; cs128 skips `tests/` and `bench/` (the analyzer took 7 s per test file, 0.02 s per header). `--query-driver` and `clang-tidy.checks` can only live here. |
| `.vscode/launch.json`, `.vscode/tasks.json` | done | cp's own: the test picker lists today's tests; `xmake f` without `-y`; matrix and bench labels current. |
| `.github/workflows/*` | todo | No lint job. |
| `Doxyfile` | todo | C++20 view done. |
| `docs/guide/bits.md`, `views.md`, `traits.md`, `sys.md` | todo | Modules cut: delete, update `SUMMARY.md`. |
| `docs/guide/num.md`, `ds.md`, `debugging.md`, `io.md`, `getting-started.md`, `language-levels.md`, `README.md` | todo | Follow the cuts, the floor, `inplace_vector`, `CP_DUMP`. |
| `docs/superpowers/specs/2026-11-04-cp-library-design.md` | todo | Mark superseded sections. |
| `docs/superpowers/review-backlog.md` | todo | Its live items are folded in here; delete once the owner agrees. |
