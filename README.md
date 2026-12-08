# SIMD JSON 解析器

C++20 / x86-64 / SSE2。输入 UTF-8 文档，输出持有自身数据的 JSON 值树。命令行默认输出紧凑 JSON，支持从文件或标准输入读取，错误位置采用从零开始的字节偏移。

在项目目录中构建和运行：

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
echo '{"items":[1,true,null],"text":"你好"}' | build/json_parse
build/json_parse --check document.json
build/json_bench
~~~

库入口在 json.hpp。parse 返回 Value，data 为 std::variant，通过 std::get 或 std::visit 读取。数字在校验整数、小数和指数语法后保留原始文本，避免大整数和十进制数在解析时丢失精度。对象保留成员顺序和重名键。字符串验证原始 UTF-8，解码转义与 UTF-16 代理对，拒绝孤立代理项。单份文档限 256 层容器，整个输入、索引和值树驻留内存。

scan.cpp 每次读 16 字节，用 SSE2 比较引号、反斜杠及结构字符。根据连续反斜杠的奇偶性排除转义引号，用前缀异或得到字符串区间，输出字符串边界和有效标点的位置。短尾块逐字节读取。json.cpp 消费索引，验证语法、解码标量并构造对象树。--scalar 只更换分类步骤，适合对照。

测试使用 Python 标准库对照合法输入的解析结果，并覆盖非法编码、跨块转义和嵌套边界。基准用同一份 4 万条合成记录，交替运行两种分类后端，预热后取 9 轮吞吐中位数。scan 含索引分配与销毁；parse+destroy 还含值树构造与释放。两项均排除文件 I/O 和序列化。
