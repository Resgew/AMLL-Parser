#define AMLL_PARSER_IMPLEMENTATION
#include "amll_parser.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::string_view input(reinterpret_cast<const char*>(data), size);

    const amll_parser::ParseOptions configs[] = {
        {.require_line_key = true, .allow_ms_suffix = false, .strict_time_parsing = false},
        {.require_line_key = false, .allow_ms_suffix = true, .strict_time_parsing = false},
        {.require_line_key = false, .allow_ms_suffix = true, .strict_time_parsing = true},
    };

    for (const auto& opts : configs) {
        auto doc = amll_parser::parse_ttml_document(input, opts);
        if (doc) {
            auto amll = amll_parser::to_amll_lyrics(*doc);
            (void)amll;
        }
    }
    return 0;
}
