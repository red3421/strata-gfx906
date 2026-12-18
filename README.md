# Strata on modded MI50 / Vega II (gfx906), Windows

Strata 引擎在魔改显卡（Vega II / 魔改 MI50，gfx906）+ Windows 上的完整可运行版本，含引擎源码改动、App 接线与解压即用便携包。
ps：经过3天，烧了11亿token终于强兼了
## 这是什么

- **上游**: [Niko1221/Strata](https://github.com/Niko1221/Strata)
- **目标硬件**: AMD Vega II / 魔改 MI50（gfx906，需魔改驱动，Windows）
- **状态**: 引擎端到端跑通（generate / serve / app 聊天 / 图片识别），

## 关键改动（相对上游）

| 文件 | 改动 | 解决的问题 |
|---|---|---|
| `engine/src/kernels/gemm.cu` + `gemm.hpp` | MMVF（multi-matrix vector fused）路径 | prefill BF16 GEMM 在 gfx906 报 Tensile error 303 |
| `engine/src/kernels/sampler.cu` | `sample_tokens` 内 host 侧 CPU argmax（env `STRATA_HOST_GREEDY` 默认开） | `sampler_greedy_kernel` 设备启动在魔改驱动上 0xC0000005 |
| `engine/src/core/verify_kernels.cu` | `argmax_rows_wanted()` gfx906 → false | 绕开 gfx906 未编译的 argmax_rows |
| `terminal/strata_control/qwen4_fit.py` | 增加 vega2/gfx906 条目 | 让引擎兼容性检查认识这张卡 |
| `terminal/setup.py` | hip_devices 解析器兼容 `compute capability` 输出 | GPU 探测不再误报 unknown |

运行时配置（非代码）：`--kv int8`、`STRATA_SPEC_FIXED=1`。模型本体未改动。

## 构建（gfx906）

```bat
cd C:\strata
rebuild.cmd strata        :: vcvars64 + ninja -C build-906-win-o2
```
CMake 关键项：`-DSTRATA_HIP_GFX906=ON -DCMAKE_HIP_ARCHITECTURES=gfx906 -mcode-object-version=5`，ROCm SDK 在 `.rocm-win\`（Windows ROCm wheel 解包）。

## 运行

1. 双击 `启动.bat`（或 `set STRATA_REAL_ENGINE=1 & set STRATA_PORT=8801 & cd app\host & node server\index.mjs --dist dist`）
2. 浏览器自动打开 `http://127.0.0.1:8801`
3. 网页里下载模型 → 点加载 → 聊天

模型目录、serve 配置见 `GFX906.md`（如有）与 `C:\strata-models\`。

## 已知限制

- 引擎 code object 仅 gfx906，其他架构需重编
- 图片识别走 CPU 读图器（strata-vision，GPU 版未为 gfx906 编译）
- 16GB RAM 需靠 page cache 承载专家缓存（23+ GiB）
