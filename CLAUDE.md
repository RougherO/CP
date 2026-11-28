# Working on cp

Read `docs/superpowers/decisions.md` and `docs/superpowers/file-audit.md` first. They hold the vision, the rules and
the per-file state.

## Discuss, then edit

Present findings and the exact change (diff or method), then wait for the owner's yes. No exceptions for
"behaviour-preserving" or "small" fixes, docs or ledger text. Commit only when asked.

## See what the owner sees

Check in the project itself, as the owner's editor does. Never check through a scratch copy, a stub `.cpp` or
hand-written flags. A check that bypasses the project's config proves nothing about the project.

- **VS Code diagnostics first:** `mcp__claude-vscode__getDiagnostics` with the file's `file://` URI returns the
  Problems tab: clangd, clang-tidy, include-cleaner. Run it before and after every change to a file.
- **clang-tidy CLI** (clangd skips `clang-analyzer-*` and a few slow checks): run it on the header's unit from the
  `headers` target, with the project's `compile_commands.json`:
  `clang-tidy -p . --header-filter='include/cp/<path>\.hpp' build/.gens/headers/linux/x86_64/debug/headers/cp_<path_with_underscores>.cpp`
  Needs `xmake f --tests=y` and a build that refreshed `compile_commands.json`.
- **Navigate with tools, not grep/sed:** the `LSP` tool (clangd) for references, definitions, workspace symbols and
  hover; "unused" is proven by find-references. grep only for what clangd cannot see (macros in docs, Lua, YAML).
- **Inventory comes from tools:** the Doxygen output of `xmake docs` lists every entity with its location and brief.
  Never maintain hand-written lists of code.
- **Metrics are alarms, not targets:** a complexity or size finding is fixed by flattening or recorded as an
  exception, never by splitting into helpers just to pass. Indirection is judged by the audit rubric, not by tools.
- **Build and tests:** `xmake build <target>` and `xmake run <target>` for the module's tests (stdin closed:
  `</dev/null`). Hot paths: `xmake bench`, compared with the baseline.
- **Formatting:** `clang-format` with the root `.clang-format`.
- **Compilers and levels:** `xmake matrix` for GCC/Clang/MinGW × C++20/23/26 before calling a file done.

If a check reports nothing where the editor shows findings, the check is wrong. Fix the check, never trust the
silence.
