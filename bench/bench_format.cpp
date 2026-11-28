// cp's integer formatter against std::to_chars, writing every number of an input as the writer does.
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include <benchmark/benchmark.h>

#include "cp/io/format.hpp"

namespace {

using I64 = std::int64_t;

constexpr int k_numbers = 1 << 20;  // too many for the branch predictor to learn the sequence

// The inputs, by the benchmark's "kind" argument.
enum class Kind : std::uint8_t { Typical, Small, MixedLengths, Full };

constexpr std::array<std::string_view, 4> k_kind_labels {
    "0 to 10^9",
    "0 to 100",
    "1 to 18 digits, signed",
    "full int64",
};

auto random_number(Kind kind, std::mt19937_64& rng) -> I64 {
    switch (kind) {
    case Kind::Typical:
        return std::uniform_int_distribution<I64>(0, 999'999'999)(rng);
    case Kind::Small:
        return std::uniform_int_distribution<I64>(0, 100)(rng);
    case Kind::MixedLengths: {
        auto const top = static_cast<I64>(std::pow(10.0, std::uniform_int_distribution<int>(1, 18)(rng)));
        return std::uniform_int_distribution<I64>(1 - top, top - 1)(rng);
    }
    default:
        return std::uniform_int_distribution<I64>(std::numeric_limits<I64>::min())(rng);
    }
}

// The numbers, and the text std::to_chars writes for them: every candidate must write the same.
struct Input {
    std::vector<I64> numbers;
    std::string text;
};

auto write_std(char* first, I64 value) -> char* {
    return std::to_chars(first, first + std::numeric_limits<std::uint64_t>::digits10 + 2, value).ptr;
}

auto write_cp(char* first, I64 value) -> char* {
    return cp::io::detail::format_int(first, value);
}

// Each number followed by a space.
template <auto Write>
[[gnu::noinline]] auto write_all(std::vector<I64> const& numbers, char* out) -> char* {
    for (I64 const number : numbers) {
        out    = Write(out, number);
        *out++ = ' ';
    }
    return out;
}

auto make_input(Kind kind) -> Input {
    std::mt19937_64 rng(42);
    Input input;
    for (int i = 0; i < k_numbers; ++i) {
        input.numbers.push_back(random_number(kind, rng));
    }
    std::string buffer(input.numbers.size() * (std::numeric_limits<std::uint64_t>::digits10 + 3), '\0');
    char const* const end = write_all<write_std>(input.numbers, buffer.data());
    input.text            = std::string_view(buffer.data(), end);
    return input;
}

// Built once per kind: Google Benchmark calls each benchmark several times.
auto input_for(Kind kind) -> Input const& {
    static std::map<Kind, Input> inputs;
    auto [entry, added] = inputs.try_emplace(kind);
    if (added) {
        entry->second = make_input(kind);
    }
    return entry->second;
}

template <auto Write>
void run(benchmark::State& state) {
    auto const kind    = static_cast<Kind>(state.range(0));
    Input const& input = input_for(kind);
    std::string buffer(input.numbers.size() * (std::numeric_limits<std::uint64_t>::digits10 + 3), '\0');
    char const* end = buffer.data();
    for ([[maybe_unused]] auto step : state) {
        end = write_all<Write>(input.numbers, buffer.data());
        benchmark::DoNotOptimize(end);
        benchmark::ClobberMemory();
    }
    if (std::string_view(buffer.data(), static_cast<std::size_t>(end - buffer.data())) != input.text) {
        state.SkipWithError("the text differs from std::to_chars");
    }
    state.SetLabel(std::string(k_kind_labels.at(static_cast<std::size_t>(kind))));
    state.SetItemsProcessed(state.iterations() * k_numbers);
    state.SetBytesProcessed(state.iterations() * static_cast<std::int64_t>(input.text.size()));
}

}  // namespace

BENCHMARK_TEMPLATE(run, write_cp)->Name("int/cp")->DenseRange(0, 3)->ArgName("kind");
BENCHMARK_TEMPLATE(run, write_std)->Name("int/std")->DenseRange(0, 3)->ArgName("kind");

BENCHMARK_MAIN();
