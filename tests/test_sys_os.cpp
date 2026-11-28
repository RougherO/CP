#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "cp/sys/os/file.hpp"
#include "cp/sys/os/mmap.hpp"
#include "fd_helpers.hpp"

using namespace test;  // NOLINT(google-build-using-namespace): test helpers

namespace os = cp::sys::os;

namespace {

auto pattern(std::size_t size) -> std::string {
    std::string text(size, '\0');
    for (std::size_t i = 0; i < size; ++i) {
        text[i] = static_cast<char>('a' + (i % 26));
    }
    return text;
}

}  // namespace

TEST_CASE("metadata tells a file from a pipe", "[sys][os]") {
    temp_file file("abc");
    auto const file_metadata = os::File::from_fd(file.fd()).metadata();
    REQUIRE(file_metadata.is_ok());
    CHECK(file_metadata->type == os::FileType::File);
    CHECK(file_metadata->len == 3);

    test_pipe pipe;
    auto const pipe_metadata = os::File::from_fd(pipe.read_end()).metadata();
    REQUIRE(pipe_metadata.is_ok());
    CHECK(pipe_metadata->type == os::FileType::Pipe);
}

TEST_CASE("position is where the next read starts", "[sys][os]") {
    temp_file file("skip|rest");
    REQUIRE(seek(file.fd(), 5) == 5);
    auto input          = os::File::from_fd(file.fd());
    auto const position = input.position();
    REQUIRE(position.is_ok());
    CHECK(*position == 5);

    std::string buffer(16, '\0');
    auto const count = input.read(buffer);
    REQUIRE(count.is_ok());
    CHECK(buffer.substr(0, *count) == "rest");
}

// An interactive judge writes a line and waits for the answer: read must return what has arrived.
TEST_CASE("read on a pipe returns what has arrived, then 0 once the writer closes", "[sys][os]") {
    test_pipe pipe;
    auto input = os::File::from_fd(pipe.read_end());
    std::string buffer(1 << 16, '\0');

    pipe.write("12 34\n");
    auto const count = input.read(buffer);
    REQUIRE(count.is_ok());
    CHECK(buffer.substr(0, *count) == "12 34\n");

    pipe.close_write();
    auto const end = input.read(buffer);
    REQUIRE(end.is_ok());
    CHECK(*end == 0);
}

TEST_CASE("read reports an error, not the end of the input", "[sys][os]") {
    test_pipe pipe;
    auto output = os::File::from_fd(pipe.write_end());
    std::string buffer(16, '\0');
    CHECK(output.read(buffer).is_err());
}

// write may take only part of what it is given; calling it again with the rest writes everything.
TEST_CASE("write returns how many bytes it took", "[sys][os]") {
    std::string const text = pattern(std::size_t { 3 } << 20);
    temp_file file("");
    auto output = os::File::from_fd(file.fd());
    std::span<char const> rest(text);
    while (!rest.empty()) {
        auto const count = output.write(rest);
        REQUIRE(count.is_ok());
        REQUIRE(*count > 0);
        rest = rest.subspan(*count);
    }
    CHECK(contents(file) == text);
}

TEST_CASE("write reports an error", "[sys][os]") {
    test_pipe pipe;
    auto input = os::File::from_fd(pipe.read_end());
    CHECK(input.write(std::string_view("x")).is_err());
}

// A size that is a whole number of pages leaves no room for the '\0' in the file's last page.
TEST_CASE("a mapping is followed by a '\\0' whatever the file's size", "[sys][os]") {
    std::size_t const page = page_size();
    std::size_t const size = GENERATE_COPY(std::size_t { 1 }, page - 1, page, page + 1);
    std::string const text = pattern(size);
    temp_file file(text);
    auto const map = os::MMap::map(os::File::from_fd(file.fd()), 0);
    REQUIRE(map.is_ok());
    CHECK(map->contents() == text);
    char const* const after = map->contents().data() + size;
    CHECK(*after == '\0');
}

// An offset past the first page and off a page boundary: the mapping starts at its page.
TEST_CASE("a mapping from an offset holds the rest of the file", "[sys][os]") {
    std::size_t const page = page_size();
    std::string const text = pattern(2 * page);
    temp_file file(text);
    auto const map = os::MMap::map(os::File::from_fd(file.fd()), page + 5);
    REQUIRE(map.is_ok());
    CHECK(map->contents() == std::string_view(text).substr(page + 5));
    char const* const after = map->contents().data() + map->contents().size();
    CHECK(*after == '\0');
}
