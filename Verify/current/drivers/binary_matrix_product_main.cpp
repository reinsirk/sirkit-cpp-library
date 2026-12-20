// SPDX-License-Identifier: CC0-1.0
#include <charconv>
#include <cstddef>
#include <cstdio>
#include <iostream>
#include <string>
#include <string_view>
#if defined(__linux__)
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
template<class ReadSize, class ReadRow>
int solve(ReadSize read_size, ReadRow read_row) {
    std::size_t n{}, m{}, k{};
    if (!read_size(n) || !read_size(m) || !read_size(k)) return 1;
    BinaryMatrix a(n, m), b(m, k);
    for (auto* matrix : {&a, &b}) {
        for (std::size_t i = 0; i < matrix->rows(); ++i) {
            const auto bits = read_row(matrix->cols());
            if (bits.size() != matrix->cols()) return 1;
            matrix->set_row(i, bits);
        }
    }
    const auto c = a * b;
    static char buffer[1 << 17];
    std::setvbuf(stdout, buffer, _IOFBF, sizeof buffer);
    for (std::size_t i = 0; i < n; ++i) {
        const auto row = c.row_string(i);
        std::fwrite(row.data(), 1, row.size(), stdout);
        std::putchar('\n');
    }
    return 0;
}
}

int main() {
#if defined(__linux__)
    // 通常ファイルなら、各行をコピーせず既知の列数で切り出す。
    struct stat st{};
    if (fstat(STDIN_FILENO, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0) {
        const auto size = static_cast<std::size_t>(st.st_size);
        void* mapping = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, STDIN_FILENO, 0);
        if (mapping != MAP_FAILED) {
            const char* cur = static_cast<const char*>(mapping);
            const char* end = cur + size;
            auto skip = [&] { while (cur != end && *cur <= ' ') ++cur; };
            auto number = [&](std::size_t& value) {
                skip();
                const auto parsed = std::from_chars(cur, end, value);
                cur = parsed.ptr;
                return parsed.ec == std::errc{};
            };
            auto row = [&](std::size_t width) {
                skip();
                if (static_cast<std::size_t>(end - cur) < width) return std::string_view{};
                const std::string_view bits(cur, width);
                cur += width;
                return bits;
            };
            const int status = solve(number, row);
            munmap(mapping, size);
            return status;
        }
    }
#endif
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    std::string line;
    auto read_row = [&](std::size_t) {
        if (!(std::cin >> line)) return std::string_view{};
        return std::string_view(line);
    };
    return solve([](std::size_t& value) { return bool(std::cin >> value); }, read_row);
}
