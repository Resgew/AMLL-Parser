#define AMLL_PARSER_HEADER_ONLY
#include "amll_parser.hpp"

int header_only_tu2_count_lines(const char* xml) {
    auto res = amll_parser::parse_ttml(xml);
    if (!res) {
        return -1;
    }
    return static_cast<int>(res->lines.size());
}
