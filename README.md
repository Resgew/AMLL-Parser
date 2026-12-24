# amll-parser

零外部依赖的 C++20 单头文件 AMLL-TTML 歌词解析库（MIT License）。

本仓库为 100% AI 生成。

## 使用示例

```cpp
#define AMLL_PARSER_IMPLEMENTATION
#include "amll_parser.hpp"

auto doc = amll_parser::parse_ttml_document(xml_text);
if (!doc) {
    // doc.error().message
}

auto amll = amll_parser::to_amll_lyrics(*doc, {.translation_language = "zh-Hans"});
```

## 构建与测试

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

可选本地对拍外部 fixture 目录：

```bash
./build/Release/amll_parser_test --upstream-fixtures /path/to/ttml/tests/fixtures
```
