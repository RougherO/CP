# Decisions and views

The project's standing decisions. Read this first in a new session or after compaction; `file-audit.md` tracks the
per-file work. [owner] = decided by the owner; [proposed] = waiting for the owner.

## What cp is

A contest toolkit: fast I/O plus what contestants want and their judge's standard library does not give them. Not a
standard library, not a backport library, not a renamed std. [owner, 2026-11-21]

**Scope, cut to what the owner needs now** [owner, 2026-11-22]. Everything else is deleted:

1. Fast reader/writer, direct substitutes for `cin`/`cout`. Formatters stay for every iostream manipulator
   (`precision`, `float_format`, `width`, `fill`, `show_plus`, `show_bool_words`, `base`, `skip_ws`) plus `arg_sep`
   and `range_sep`. Brackets, quotes and field names become dump's fixed style, not public formatters. No wrapping.
   Plain structs print through dump only (`io_kind_of` takes a read/write/dump direction); `read`/`write` reject them.
2. Short integer names, 128-bit included: `aliases/aliases.hpp` absorbs `num/int128.hpp`; literals stay.
3. `modint`.
4. `ds::inplace_vector`: the contest subset (`push_back`, `emplace_back`, `pop_back`, `[]`, `size`, `empty`,
   `clear`, iterators, `front`, `back`), each member exactly as `std::inplace_vector`.
5. `CP_DUMP`, `CP_CHECK`, `CP_MAIN`; `all.hpp` keeps `using namespace cp; using namespace std; using namespace aliases;`.
6. `util::Option<T>` (values and references, one API) and a lean `util::Result<T, E>` (`Result<void, E>` for
   `read`), with Rust's names.
7. Tooling: bundle, matrix, bench (iobench folded in), Doxygen docs with the guide and examples of kept modules.

Deleted: `num/consts`, `traits` (what io needs moves to `detail` as concepts), `debug/source_location`
(`std::source_location`), `detail/located_arg`, `detail/precondition` (→ `CP_CHECK`), `detail/range`
(`std::ranges`), `num/int128` (→ aliases), wrapping, the iobench task, and their tests, examples and guide pages.

Order of work, leaves first: config, aliases, util/option, util/result, CP_CHECK, sys, format/parse, codec,
reader/writer, dump, modint, inplace_vector, tooling.

## Rules

- **C++20 floor.** C++23/26 facilities only behind `__cpp_lib_*` checks. [owner, 2026-11-21]
- **No wrappers or renames of std.** If std has it at C++20, cp does not re-export, rename or backport it:
  contestants call `std::popcount`, `std::span`, `std::midpoint`. [owner, 2026-11-21]
- **Backport only what judges lack and contestants want**, under std's name and behaviour, `using std::x;` once
  available: `inplace_vector`. [owner, 2026-11-21]
- **cp's own facilities have one API in every standard**: no type whose members change with `-std`. [owner]
- **Maybe-absent value or reference in a public API:** `util::Option<T>` / `util::Option<T&>`; always-present: `T&`.
  Raw pointers only as private members. [owner, 2026-11-22]
- **Getter/setter:** same name, setter returns the old value (`tie()` / `tie(w)`). [owner]
- **Lifetimes are the user's responsibility**; no owned copies or deleted overloads to guard them. [owner]
- **Macros are fine where they make things simpler** (`CP_CHECK`, `CP_DUMP`). [owner, 2026-11-21]
- **Readable code:** public API first, implementation in logical chunks separated by blank lines, no indirection that
  is not paid for, names say what, comments say why. [owner, 2026-11-21]
- **Lean:** deletion beats addition; nothing speculative; no comment clutter; no undecided disables. [owner]
- **Naming** [owner, 2026-11-23]: dev-config's rules (OrderBook's style). CamelCase types, enums, enumerators, concepts,
  type aliases and template parameters; snake_case functions, variables and members; `m_` on private/protected data
  members and member functions, `s_` static members, `g_` mutable globals, `k_` compile-time constants; macros `CP_`
  upper case. Exempt by pattern only: std's `_t` (trait results, tag types such as `none_t`) and `_v` (trait values).
  Other names std or contestants need verbatim (`value_type`, `iterator`, `num::consts`, `util::None`,
  `util::in_place_err`, the `aliases` shorthands) get an inline `NOLINT(readability-identifier-naming)` with the
  reason, never a list in `.clang-tidy`. Applied unit by unit as each file is audited, not as one mass rename.
  No cp name equals a std name unless it is std's entity.
- **Option and Result** [owner, 2026-11-29]: Rust's names: `Option`, `None`, `Result`, `Err`, `in_place_err`. No `Ok`:
  a plain value converts into a `Result`, and `Result<void, E>` succeeds with `return {};`.
- **Integer type names in cp's code** [owner, 2026-11-29]: std's (`std::uint32_t`); `aliases::u128`/`i128` only where
  std has no name. The aliases are the contestants' shorthands.
- **Tool configs** [owner, 2026-11-29]: cp's `.clang-format`, `.clang-tidy`, `.clangd` and `tests/.clang-tidy` (also in
  `bench/`), with dev-config's `.editorconfig` and `.vscode/settings.json`/`extensions.json`, are one shared set,
  mirrored to `~/Programming/dev-config` and HFT/OrderBook; a project adds only a
  `# Project-specific` block (cp: missing includes for `include/` in `.clangd`, and `examples/.clang-tidy`). Only
  values that differ from the tools' defaults; a comment only where the reason is not obvious. clang-tidy, off:
  cppcoreguidelines aliases, `pro-type-cstyle-cast` (a subset of `google-readability-casting`, which is on), hot-path
  idioms (unchecked `[]`, non-constant array index, pointer arithmetic, `reinterpret_cast`, signed bitwise),
  `easily-swappable-parameters`, `owning-memory`, `include-cleaner` (clangd reports includes), `avoid-pragma-once`.
  Magic numbers are checked in library code (decimal powers and bit counts are named `constexpr` locals) and not in
  tests and benchmarks. Trailing return types for functions only (`TransformLambdas: none`); structs whose members are
  all public are exempt from `non-private-member-variables-in-classes`. `misc-unused-parameters` on and
  `-Wunused-parameter` kept. clangd: `FastCheckFilter: None` (measured on a test file: parse 1.2 s, all non-analyzer
  checks ~0.5 s, the analyzer 7.4 s, which clangd never runs; cs128 and the CLI run it), `MacroFilter: FuzzyMatch`,
  header insertion on (the `--header-insertion=never` flag removed).
- **Function names** [owner, 2026-11-28]: a function that writes or changes something is verb + object (`write_digits`,
  `parse_int`); one that computes a value is a noun for it (`digit_value`, `digit_lanes`). The same job for other
  types is an overload, never a width or type in the name. Ranges and preconditions go in `@pre`, never in the name;
  no technique names (`sse2`, `jeaiii`, `fast`).
- **OS access only through `cp::sys::os`** [owner, 2026-11-23], modelled on Rust's `std::fs`/`std::io`: every
  `#ifdef _WIN32` lives there. `os::File` borrows a descriptor (never closes it), move-only (reading consumes input);
  `metadata()` (`FileType` enum + `len`), `position()`, `read(span)` and `write(span)`, symmetric: one OS call each,
  returning the byte count, `EINTR` retried, capped at `MAXDWORD` on Windows. No `read_all`/`write_all` until a second
  caller needs one; then both, as a pair. `os::MMap::map(file, offset)`: the file from `offset` to its end, followed
  by a '\0' (a reserved zero page; Windows 10 1803+ placeholders, `supported()` false before). Errors are
  `std::error_code` via `os::last_error()`. `std::FILE*` is never taken: its buffer would be skipped.
- **The '\0' sentinel after in-memory input** stays [owner, 2026-11-23]: measured with Google Benchmark, 3-9 % on
  integers and ~20 % on words; prefetching (`MAP_POPULATE`, `madvise`) measured no gain and is not used.
- **`config.hpp` is included only where something from it is used** [owner, 2026-11-23]; its "first in every header"
  brief is revisited in the config unit.
- Terse one-line `///` docs on every API. Fix every clang-tidy finding. No host assumptions.

## How the owner wants work done

- Discuss design before implementing; show exact methods and what each does, not a sketch.
- Logic changes: inline `Edit`s, so the diff shows in the editor. Mechanical changes (formatting): one tool pass.
- Never install or download on the owner's behalf; run xmake with stdin closed. Commit only when asked.
- Before acting on a decision, check this file and the code instead of asking again.
- **Tests** [owner, 2026-11-23]: each unit discards its old tests and writes fresh ones, one per distinct behaviour
  (edge cases, error paths); no repeated or trivial checks. Old tests are only read for a missed behaviour. Test
  helpers never use the code under test. Example: `tests/test_sys_os.cpp`.
- **Performance method** [owner, 2026-11-25]: measure at `-O2`, as judges compile (`xmake bench` builds use
  `set_optimize("faster")`; release mode alone is `-O3`). Profile before changing code: `perf stat` per item with a
  fixed iteration count, `perf record`/`annotate` for hot instructions, the generated assembly for what the compiler
  did. Check that hot templates inline at `-O2`. Branch only on predictable data; random data (signs) goes branch-free.
  SWAR/SIMD only where measured on realistic input distributions. Compare candidates within one run (pinned core,
  interleaved repetitions); a large swing with identical source is code layout, to be investigated, not recorded.
- **Library batteries first** [owner, 2026-11-25]: tests and benchmarks use what Catch2 and Google Benchmark provide
  (`GENERATE`, `TEMPLATE_TEST_CASE`, fixtures, matchers; `BENCHMARK_TEMPLATE`, `Args`/`DenseRange`, fixtures,
  `BENCHMARK_MAIN`), and std everywhere. Hand-roll only for a stated reason (no library generates random input, so
  `<random>` does).
- **Tooling** [2026-11-23]: compile_commands.json is written only by a build (the `autoupdate` rule with
  `lsp = "clangd"` keeps packages `-isystem`); scratch builds set `CP_ISOLATED_BUILD=1`. clangd: `--query-driver` in
  the editor settings; `BuiltinHeaders: QueryDriver` removed (GCC's intrinsic headers broke clang on MinGW); the
  include-cleaner findings on Win32 names are clangd's documented umbrella-header limitation and are left alone
  (`<windows.h>` stays the only Windows include, through `sys/os/windows.hpp`).

## Library state (2026-11-21, in progress)

Done in the working tree, uncommitted:

- Formatting and clang-tidy: see **Tool configs** under Rules. The library was reformatted in one pass; includes are
  sorted and regrouped.
- Floor C++20 in `xmake.lua`, matrix, CI, Doxyfile.
- Cut: `bits`, `views`, `ds/span`, `ds/ssize`, `debug/unreachable`, `sys/cpu`, `num/arith`, `num/cmp`, `num/wide`,
  `detail/double_int` (`wide_int` dropped [owner]), with their tests, examples and benchmark.
- `modint` uses `u128`/`i128` and `std::in_range` directly.
- `CP_CHECK` with checks off: `static_cast<void>(0)` (nothing evaluated, nothing compiled) [owner].

Decided, not yet done (see `specs/2026-11-21-cxx20-floor-and-cuts-design.md`):

- `io::in()`, `io::out()`, `io::err()`: functions returning function-local statics instead of global variables
  (defined start-up order across translation units, nothing built that is unused) [owner, 2026-11-23]; benchmark with
  `bench_io` before landing. Reader: maps a regular file with input left (`os::MMap`) when supported, else reads it as
  a stream (`os::File::read`); dispatch with `std::visit` over overloaded members, not if/else [owner].
- **Parsing, `io/parse.hpp`** [owner, 2026-11-25]: `parse_int` is one plain digit loop for every base 2–36 and every
  width (128-bit included); `parse_float` is `std::from_chars`, accepting a leading `+`; floating-point `from_chars` is
  required, the strtod fallback is dropped. Errors are `std::errc`; a failure changes neither the value nor the cursor.
  A parser stops at the first byte that is not part of the number; the reader checks what follows. Three measured
  fixes (perf, GCC `-O2`): `[[gnu::always_inline]]` (out of line, `largest / base` divided per call: 2× slower), the
  overflow check branches on the magnitude only (GCC had branched on the random digit), the sign is skipped without a
  branch (0.5 mispredictions per token on mixed signs: −21% cycles). SWAR (8 digits per step) and SSE2 (16 per step)
  were measured and rejected: 26–107% slower on typical and small numbers, faster only on random lengths and 19-digit
  numbers.
- **Formatting, `io/format.hpp`** [owner, 2026-11-28]: integers only, base 10: `format_int(first, value)` writes a
  branch-free sign, then constrained `write_digits` overloads by width. Up to 2^32: jeaiii (one multiply by a
  `reciprocal`, then ×100 per digit pair; one if-chain on magnitude). Above: SSE2 (Muła: 16 digits in one vector,
  leading zeros dropped by `movemask` count, copied from a padded buffer); without SSE2, and above 64 bits,
  `std::to_chars`. Other bases and floats: the writer calls `std::to_chars` itself (`format_float`, `snprintf` and the
  `max_*_chars` helpers deleted; the bound is `digits10 + 2`). Measured (GCC/Clang `-O2`, 2^18–2^20 numbers): the old
  divide-by-100 loop lost to std on small numbers (a latency chain); a random-sign branch cost up to 1.9×; the
  hybrid beat jeaiii alone by 34% on random lengths; a `switch` jump table and a branch-free 10-digit form lost on
  typical and small numbers; removing the SSE2 path's store-forwarding stall (register shift, scalar split) was
  25–100% slower; `[[gnu::always_inline]]` +13–51%. Result vs `std::to_chars` (GCC): 261/166, 628/315, 100/67,
  187/68 M/s on 0–10^9, 0–100, mixed signed, full int64. With 4096 repeated inputs the branch predictor learnt the
  sequence and made std look 2× faster on random lengths: inputs must be too many to memorise.
- **Delimiters** [owner]: `read` splits on whitespace like Rust's `split_whitespace` (runs collapse), on the fused fast
  path: parse at the cursor, then require whitespace. A character or predicate delimiter splits like Rust's `split` /
  Python's `split(sep)`: each occurrence ends one field, empty fields are kept, and whitespace is field content unless
  the predicate says otherwise. The field is cut first, then parsed (measured about 25% slower on typical ints, which is
  why whitespace keeps the fused path). No substring delimiters. An integer delimiter cannot be a digit or a letter.
- **Options** [owner, names open]: the delimiter, base, float format and other reading options are modifiers on a
  short-lived object from `in()`, e.g. `in().split(',').base(16).read(…)`, lasting only as long as that object; the
  same scheme applies to the writer with `out()`. This replaces manipulators that stick to the stream and formatters
  passed inside the call. Names are chosen in the reader unit.
- **Forms of `read`** [owner]: `read(x…)` fills existing objects; reusing them across records is the fast idiom (no
  allocation). `read<T…>(io::args(…)…)` returns values, with one `io::args` per type carrying its constructor
  arguments (none means default-built). `read` takes nothing else. Measured (`bench_read_forms`, records
  `word k a1…a8`): every form that builds new objects ran at 15.1–16.3M records/s and reuse at 16.8M; counted moves
  did not predict speed.
- `traits` → `detail`, on C++20 concepts (the detection idiom, `unsigned_of` and `is_variable` are already deleted); `source_location` → `std::source_location`; `detail/range.hpp` → `std::ranges`.
- `static_vector` → `ds::inplace_vector` (contest subset); `reader` tie as `util::Option<writer&>`.
- `util::Result`: cp's own class in every standard, no `std::expected` base; monadic members open.
- **Dumper** [owner]: `io::dumper` with `here()`, `names()`, `dump()`, stream/style getters and setters, one
  constructor taking options (a `writer&`, a formatter) in any order, constrained against `dumper` itself;
  `inline dumper dump;`; `CP_DUMP(...)` = `dump.here().names(#__VA_ARGS__).dump(__VA_ARGS__)`. Names: one entry per
  argument, formatters included, split at top-level commas, `_` = no key. Output `[main.cpp:12] n = 3 | v = [1, 2]`.
- `detail/located_arg.hpp` deleted; `read` reports bad input without the caller's line [owner].
- Readability rewrite of every surviving file, reviewed file by file, `modint` first [owner].
- **One check** [owner]: `CP_CHECK(cond)` everywhere, cp included; `detail::check_failed(text, loc)` writes
  `file:line: function: text` to standard error (io::err's descriptor) and aborts; `read`'s bad-input report uses it
  too. Deleted: `detail::precondition`, `precondition_failed`, `report_failure`, `debug::check`. `check.hpp` does not
  include `io` (no include loop); output still buffered in `io::out` when a check fails is lost, as on a sanitizer
  abort.

## Open questions

- Contest code (`main.cpp`) config: own directory with its own `.clang-format`/`.clang-tidy`, and which checks.
- Compiler warnings from OrderBook (`-Wconversion` …) for the library build; an `xmake lint` task in CI.
- Bundler speed: 8 clang AST dumps per bundle (proposed: merge prune and shake, a PCH for std headers).
