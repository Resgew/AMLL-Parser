# AMLL-Parser

零外部依赖的 C++20 单头文件 AMLL-TTML 歌词解析库。

本仓库为 100% AI 生成。

## 集成方式

本库支持两种链接模式：

### 1. STB 风格单实现 TU（默认）

整个可执行文件或库中**只能在一个** `.cpp` 编译单元中定义 `AMLL_PARSER_IMPLEMENTATION`，其余 `.cpp` 直接 `#include "amll_parser.hpp"` 即可：

```cpp
// 在唯一一个实现 TU 中：
#define AMLL_PARSER_IMPLEMENTATION
#include "amll_parser.hpp"
```

在多个 TU 中同时定义 `AMLL_PARSER_IMPLEMENTATION` 会触发重复符号链接错误。

### 2. Header-only 模式

在包含 `amll_parser.hpp` 前定义 `AMLL_PARSER_HEADER_ONLY`，所有公共 API 会声明为 `inline`，可在任意数量的 TU 中安全包含：

```cpp
#define AMLL_PARSER_HEADER_ONLY
#include "amll_parser.hpp"
```

## 快速上手

```cpp
#define AMLL_PARSER_IMPLEMENTATION
#include "amll_parser.hpp"

amll_parser::ParseOptions parse_opts{
    .require_line_key = true,      // true 时跳过无 itunes:key 的 <p>；false 时自动分配 __auto_<n>
    .allow_ms_suffix = false,      // 是否允许 "500ms" 格式
    .strict_time_parsing = false,  // false 时非法时间回退为 0 并记录诊断；true 时直接失败
};

auto doc = amll_parser::parse_ttml_document(xml_text, parse_opts);
if (!doc) {
    // 致命错误：doc.error().code / doc.error().message
    return;
}

// 如需告警信息，必须走两步调用（一步入口 parse_ttml 不会返回 diagnostics）
for (const auto& d : doc->diagnostics) {
    // d.code / d.message
}

auto amll = amll_parser::to_amll_lyrics(*doc, {
    .translation_language = "zh-Hans",
    .romanization_language = std::nullopt,
    .fallback_to_first_translation = true,
    .fallback_to_first_romanization = true,
});
```

也可以直接调用组合入口 `amll_parser::parse_ttml(xml_text, amll_options, parse_options)`。

## API 细节

### 运行逻辑

```text
TTML 原始字符串 (UTF-8)
   │
   ▼  词法与语法解析 (detail::xml::Parser)
XML DOM 树（带命名空间 URI 解析、实体解码、最大嵌套深度 128 限制）
   │
   ▼  语义解析 (parse_ttml_document -> detail::TtmlDocParser)
TtmlResult（高保真结构化文档：完整保留多语种译文/音译、原始分组、诊断信息）
   │
   ▼  播放模型转换 (to_amll_lyrics)
AmllResult（面向渲染的扁平列表：展开背景人声、计算对唱左右位、选中译文、对齐逐字音译）
```

### 输入与输出

输入格式: UTF-8 编码的 TTML XML 字符串。

输出格式:

| 层级 | 顶层结构 | 生成函数 | 定位与适用场景 |
| --- | --- | --- | --- |
| **文档层** | `TtmlResult` | `parse_ttml_document(xml, ParseOptions)` | 高保真保留原始 TTML 全部语义，适合动态切换译文/音译语言、按段落导航、展示演唱者信息或检查非致命诊断。 |
| **播放层** | `AmllResult` | `to_amll_lyrics(TtmlResult, ToAmllOptions)` 或 `parse_ttml(xml, ToAmllOptions, ParseOptions)` | 面向渲染组件拍平结构、裁定语言、拆出背景人声行、计算对唱左右位并对齐逐字音译，可直接用于播放渲染。 |

**选型建议**：只需直接渲染歌词时使用 `AmllResult`；需要保留全部原始信息或记录告警时先调用 `parse_ttml_document()` 持有 `TtmlResult`，再按需调用 `to_amll_lyrics()`。

具体详细信息见[输出格式](/docs/amll_parser_output_format.md)。

#### 示例

以[天天天国地狱国 - Aiobahn +81 / ななひら / P丸様。](https://music.163.com/song?id=2668056312)的 [AMLL-TTML 歌词](https://github.com/amll-dev/amll-ttml-db/blob/main/ncm-lyrics/2668056312.ttml)为例。

* 输入: [2668056312.ttml](/docs/examples/2668056312.ttml)

* `TtmlResult`: [2668056312_ttml_result.json](/docs/examples/2668056312_ttml_result.json)

* `AmllResult`: [2668056312_amll_result.json](/docs/examples/2668056312_amll_result.json)

### 错误处理

致命错误:

* `ErrorCode::InvalidArgument`: 输入字符串为空。
* `ErrorCode::XmlParseError`: XML 语法错误。
* `ErrorCode::TimeParseError`: 仅当 `ParseOptions::strict_time_parsing == true` 且遇到非法或溢出时间值时触发。

非致命诊断:

* `DiagnosticCode::InvalidTime`: 默认宽松模式下，非法/溢出时间回退为 0 并追加一条诊断。
* `DiagnosticCode::InvalidAttributeValue`: `amll:obscene`（期望 true/false/1/0）或 `amll:empty-beat`（期望非负整数）。

## 构建与测试

```bash
cmake -S . -B build -DAMLL_PARSER_WARNINGS_AS_ERRORS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### Sanitizer 与模糊测试（GCC / Clang）

```bash
# ASan + UBSan
cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug \
    -DAMLL_PARSER_ENABLE_SANITIZERS=ON \
    -DAMLL_PARSER_WARNINGS_AS_ERRORS=ON
cmake --build build-san -j
ctest --test-dir build-san --output-on-failure

# libFuzzer（需要 Clang）
CXX=clang++ cmake -S . -B build-fuzz -DCMAKE_BUILD_TYPE=Debug \
    -DAMLL_PARSER_BUILD_TESTS=OFF \
    -DAMLL_PARSER_BUILD_FUZZER=ON
cmake --build build-fuzz -j
./build-fuzz/amll_parser_fuzz -max_total_time=10
```
