// cp's parsers against std::from_chars, reading every token of an in-memory input as the reader does.
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <random>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>

#include <benchmark/benchmark.h>

#include "cp/io/parse.hpp"

namespace {

using I64 = std::int64_t;

constexpr int k_tokens = 1 << 20;

// The inputs, by the benchmark's "kind" argument: integers (0-3) and floats (4-5).
enum class Kind : std::uint8_t { Typical, Small, MixedLengths, Full, Fixed6, Shortest };

constexpr std::array<std::string_view, 6> k_kind_labels {
    "0 to 10^9", "0 to 100", "1 to 18 digits, signed", "full int64", "-123.456789", "1e-20 to 1e20",
};

// The text, and the sum of every token's checksum() for checking a run.
struct Input {
    std::string text;
    std::uint64_t checksum = 0;
};

// Floats by their bits: cp and std::from_chars must agree exactly.
template <class T>
auto checksum(T value) -> std::uint64_t {
    if constexpr (std::is_floating_point_v<T>) {
        return std::bit_cast<std::uint64_t>(value);
    } else {
        return static_cast<std::uint64_t>(value);
    }
}

// '\n' before every 16th token, `separator` before the others.
void append_token(Input& input, std::string_view token, int index, char separator) {
    if (index % 16 == 0) {
        separator = '\n';
    }
    if (index != 0) {
        input.text += separator;
    }
    input.text += token;
}

auto random_int(Kind kind, std::mt19937_64& rng) -> I64 {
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

auto random_float(Kind kind, std::mt19937_64& rng, std::array<char, 64>& buffer) -> std::string_view {
    double const unit = std::uniform_real_distribution<double>(-1.0, 1.0)(rng);
    std::to_chars_result written {};
    if (kind == Kind::Fixed6) {
        written = std::to_chars(buffer.begin(), buffer.end(), unit * 1000, std::chars_format::fixed, 6);
    } else {
        written = std::to_chars(
            buffer.begin(), buffer.end(), unit * std::pow(10.0, std::uniform_int_distribution<int>(-20, 20)(rng)));
    }
    return { buffer.data(), written.ptr };
}

auto make_input(Kind kind, char separator) -> Input {
    std::mt19937_64 rng(42);
    Input input;
    for (int i = 0; i < k_tokens; ++i) {
        if (kind < Kind::Fixed6) {
            I64 const value = random_int(kind, rng);
            append_token(input, std::to_string(value), i, separator);
            input.checksum += checksum(value);
        } else {
            std::array<char, 64> buffer {};
            std::string_view const token = random_float(kind, rng, buffer);
            double value                 = 0;
            std::from_chars(token.begin(), token.end(), value);  // the value the text holds, after rounding
            append_token(input, token, i, separator);
            input.checksum += checksum(value);
        }
    }
    return input;
}

// Built once per kind and separator: Google Benchmark calls each benchmark several times.
auto input_for(Kind kind, char separator) -> Input const& {
    static std::map<std::pair<Kind, char>, Input> inputs;
    auto [entry, added] = inputs.try_emplace({ kind, separator });
    if (added) {
        entry->second = make_input(kind, separator);
    }
    return entry->second;
}

// ---- Reading one token: leaves `cursor` after it; false if it is not a whole number ----

auto is_space(char byte) -> bool {
    return static_cast<unsigned char>(byte) <= ' ';
}

auto is_comma(char byte) -> bool {
    return byte == ',' || byte == '\n';
}

template <auto IsDelimiter>
auto field_end(char const* cursor) -> char const* {
    while (*cursor != '\0' && !IsDelimiter(*cursor)) {
        ++cursor;
    }
    return cursor;
}

// cp, whitespace: parse at the cursor, then require whitespace.
template <class T>
auto cp_space(char const*& cursor, char const* last, T& value) -> bool {
    std::errc error {};
    if constexpr (std::is_floating_point_v<T>) {
        error = cp::io::detail::parse_float(cursor, last, value);
    } else {
        error = cp::io::detail::parse_int(cursor, value);
    }
    return error == std::errc {} && is_space(*cursor);
}

// cp, a delimiter: cut the field, then parse it whole.
auto cp_comma(char const*& cursor, char const* /*last*/, I64& value) -> bool {
    char const* const end = field_end<is_comma>(cursor);
    return cp::io::detail::parse_int(cursor, value) == std::errc {} && cursor == end;
}

template <auto IsDelimiter, class T>
auto std_from_chars(char const*& cursor, char const* /*last*/, T& value) -> bool {
    char const* const end    = field_end<IsDelimiter>(cursor);
    auto const [stop, error] = std::from_chars(cursor, end, value);
    cursor                   = stop;
    return error == std::errc {} && stop == end;
}

// ---- Reading the whole input; 0 if a token fails ----

// Whitespace: runs of it collapse.
template <class T, auto Read>
[[gnu::noinline]] auto sum_space(char const* cursor, char const* last) -> std::uint64_t {
    std::uint64_t sum = 0;
    T value {};
    for (;;) {
        while (*cursor != '\0' && is_space(*cursor)) {
            ++cursor;
        }
        if (*cursor == '\0') {
            return sum;
        }
        if (!Read(cursor, last, value)) {
            return 0;
        }
        sum += checksum(value);
    }
}

// A delimiter: each one ends exactly one field.
template <class T, auto Read>
[[gnu::noinline]] auto sum_comma(char const* cursor, char const* last) -> std::uint64_t {
    std::uint64_t sum = 0;
    T value {};
    for (;;) {
        if (!Read(cursor, last, value)) {
            return 0;
        }
        sum += checksum(value);
        if (*cursor == '\0') {
            return sum;
        }
        ++cursor;  // the delimiter
    }
}

template <auto Sum, char Separator>
void run(benchmark::State& state) {
    auto const kind         = static_cast<Kind>(state.range(0));
    Input const& input      = input_for(kind, Separator);
    char const* const first = input.text.c_str();
    char const* const last  = first + input.text.size();
    for ([[maybe_unused]] auto step : state) {
        std::uint64_t sum = Sum(first, last);
        benchmark::DoNotOptimize(sum);
        if (sum != input.checksum) {
            state.SkipWithError("a token failed or the checksum differs");
            return;
        }
    }
    state.SetLabel(std::string(k_kind_labels.at(static_cast<std::size_t>(kind))));
    state.SetItemsProcessed(state.iterations() * k_tokens);
    state.SetBytesProcessed(state.iterations() * static_cast<std::int64_t>(input.text.size()));
}

// Named, because a template argument list with commas cannot go into a macro.
constexpr auto k_int_space_cp    = sum_space<I64, cp_space<I64>>;
constexpr auto k_int_space_std   = sum_space<I64, std_from_chars<is_space, I64>>;
constexpr auto k_int_comma_cp    = sum_comma<I64, cp_comma>;
constexpr auto k_int_comma_std   = sum_comma<I64, std_from_chars<is_comma, I64>>;
constexpr auto k_float_space_cp  = sum_space<double, cp_space<double>>;
constexpr auto k_float_space_std = sum_space<double, std_from_chars<is_space, double>>;

}  // namespace

BENCHMARK_TEMPLATE(run, k_int_space_cp, ' ')->Name("int/space/cp")->DenseRange(0, 3)->ArgName("kind");
BENCHMARK_TEMPLATE(run, k_int_space_std, ' ')->Name("int/space/std")->DenseRange(0, 3)->ArgName("kind");
BENCHMARK_TEMPLATE(run, k_int_comma_cp, ',')->Name("int/comma/cp")->DenseRange(0, 3)->ArgName("kind");
BENCHMARK_TEMPLATE(run, k_int_comma_std, ',')->Name("int/comma/std")->DenseRange(0, 3)->ArgName("kind");
BENCHMARK_TEMPLATE(run, k_float_space_cp, ' ')->Name("float/space/cp")->DenseRange(4, 5)->ArgName("kind");
BENCHMARK_TEMPLATE(run, k_float_space_std, ' ')->Name("float/space/std")->DenseRange(4, 5)->ArgName("kind");

BENCHMARK_MAIN();
