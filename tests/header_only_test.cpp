#define AMLL_PARSER_HEADER_ONLY
#include "amll_parser.hpp"

#include <cstdio>

int header_only_tu2_count_lines(const char* xml);

int main() {
    constexpr const char* kXml =
        R"(<tt xmlns="http://www.w3.org/ns/ttml" xmlns:itunes="http://music.apple.com/lyric-ttml-internal">)"
        R"(<body><p begin="1.5s" end="2.5s" itunes:key="L1">Hello</p></body></tt>)";

    auto doc = amll_parser::parse_ttml_document(kXml);
    if (!doc || doc->lines.size() != 1 || doc->lines[0].start_time != 1500) {
        std::fprintf(stderr, "[FAIL] header-only main TU parse failed.\n");
        return 1;
    }
    if (header_only_tu2_count_lines(kXml) != 1) {
        std::fprintf(stderr, "[FAIL] header-only secondary TU parse failed.\n");
        return 1;
    }
    std::printf("Header-only multi-TU test passed.\n");
    return 0;
}
