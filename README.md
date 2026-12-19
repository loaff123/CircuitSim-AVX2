# CircuitSim AVX2

[Open the interactive circuit](https://loaff123.github.io/CircuitSim-AVX2/) · [中文演示](https://loaff123.github.io/CircuitSim-AVX2/?lang=zh) · [简体中文](#简体中文) · [All nine measurements](BENCHMARK.md)

At the first clock edge, the two flip-flops change from `00` to `10`. The four outputs have already been sampled as `0011`. Step through the other 15 cycles, select a waveform column, or compare the running digest against [the scalar trace](results/feedback.csv).

[solution.cpp](solution.cpp) is a single-file C++20 simulator for synchronous circuits. It schedules gates in dependency order and processes 256 independent stimuli per AVX2 vector. On my Ryzen 5 5600GT, it matched every public output on all three interleaved rounds. Speedups ranged from **1.142× to 3.829×**, with a **1.648× geometric mean**. The browser shows recorded native timings alongside a separate, small JavaScript simulation.

## Reproduce

Use Python 3.11+ and G++ with C++20 and OpenMP on PATH. I used Windows 11, WinLibs GCC 16.1.0 UCRT POSIX r4 and 12 logical CPUs. The fast path uses GCC's x86-64 calling convention support, Windows virtual memory and AVX2. A portable C++ path runs on other builds or when executable memory is unavailable. Only the Windows configuration was measured. The harness expects the supplied valid circuit format.

Run from the repository root. No Python packages are needed. On Windows, choose an ASCII-only build or temp path if the linker cannot handle your path.

```powershell
python verify.py
python verify.py --public --report fresh.json
python verify.py --control --report experiment.json
```

- The first command rebuilds the scalar trace, checks two backends against the independent oracle, and exercises repeated calls at 1, 3 and 12 requested OpenMP threads. A failure triggers a reduced input in `failed.txt`.
- The second compiles the unchanged grader with the solution and compares every output byte on all nine public inputs, allowing CRLF normalization. The third tests the effect of retaining values in vector registers on cases 1, 4 and 7.
- For the paired comparison, supply your own trusted, compatible baseline built on the same CPU with the same flags. Run `python verify.py --baseline path/to/reference.exe --threads 12 --report paired.json`. The checker alternates three pairs, reversing the starting role on even cases. It inherits the process CPU set and priority. The original baseline executable and its source are excluded. Without that executable you can reproduce correctness, candidate timing and the register experiment independently.
- Open [docs/index.html](docs/index.html) locally for an offline copy. The whole `docs` directory is self-contained. `python export_site.py` validates the recorded source hash, ratios and run counts, then rebuilds the data script from [full.json](results/full.json). Pages serves `main /docs`.

For a single input, this PowerShell example uses a local ASCII staging name for the grader.

```powershell
Copy-Item -LiteralPath .\数据\grader.cpp -Destination .\grader-stage.cpp
g++ -O2 -std=c++20 -march=native -fopenmp grader-stage.cpp solution.cpp -o sim.exe
$env:OMP_NUM_THREADS = '12'
Push-Location .\数据
..\sim.exe inputs/input_01.txt
Pop-Location
```

## What runs inside simulate()

Every call starts from zero flip-flops and builds a new schedule. An iterative postorder walk handles deep chains, repeated fan-in and arbitrary gate numbering. Boolean identities simplify constants and aliases. The Windows backend emits straight-line AVX2 blocks into writable memory, changes it to read/execute, and frees it on return. No code or results persist across calls. Each worker owns its state. Output masks accumulate in 64 digest bit planes before a final transpose.

The native path selects circuits with at least 32 gates and 256 stimulus-cycles. It runs two packs per job, with a smaller last job when needed. A job with two packs reuses one block for both. Independent tests include all eight gate types, zero gates, direct outputs, both MUX branches, flip-flop swaps and uneven batches. See [method, limitations and raw times](BENCHMARK.md).

## 简体中文

[在线逐周期演示](https://loaff123.github.io/CircuitSim-AVX2/?lang=zh) · [九组实测和优化分析](BENCHMARK.md) · [单文件实现](solution.cpp)

第一个周期中，两个触发器的旧状态为 `00`，采样的四位输出是 `0011`，时钟沿之后才变成 `10`。可以逐步播放、点击任意波形列，也可以用左右方向键查看上一周期和下一周期。页面右侧显示累计摘要，便于和[标量计算结果](results/feedback.csv)核对。

九组公开输入每组有 50 万个门、8,192 个触发器、4,096 组激励，每组跑 512 周期。三轮交错测试的所有输出均匹配。实测加速 **1.142–3.829 倍**，几何平均 **1.648 倍**。网页用 JavaScript 演示小电路，大规模数据来自本机原生 C++ 仿真。没有运行七组隐藏测试。

### 复测

把 G++ 和 Python 3.11 以上版本放在当前终端的 PATH 中，从仓库根目录执行上方命令。无需安装第三方 Python 包。

1. `python verify.py` 重建标量轨迹，分别对拍默认路径和通用 C++ 路径。每条路径检查 217 个用例和 757,116 个逐周期信号值。
2. `python verify.py --public --report fresh.json` 用原评分器重新编译，对比九组全部输出。选择尚不存在的报告文件名。
3. `python verify.py --control --report experiment.json` 在第 1、4、7 组比较是否保留寄存器中间值。若自行持有同机同参数编译的可信基线，可用上方 `--baseline` 命令交错复测。仓库不包含基线程序或参考解源码。
4. 下载后直接打开 `docs/index.html` 即可离线使用中文演示。在线版默认英文，可切换中文。重新生成图表数据用 `python export_site.py`。

实现按依赖排序，化简常量和重复输入。Windows x64 的 G++ AVX2 路径将每 256 组激励放在同一个向量中，按块生成本次调用使用的指令。小电路或没有可用执行内存时走通用路径。每周期先用旧值计算，采样后再同步写回。编译指令和其他预处理都计入时间。

## Credits and license / 来源与许可

Circuit interface, public inputs, expected outputs and grader from Wendystar0628 / AI-All-Round-Bench, revision `4731f58f5000a560d8c518aa84dc560a389ec08b`, © 2026 Wendystar. [Original MIT notice](原题许可.txt) · [Project MIT license](LICENSE).

电路接口、公开输入、标准输出和评分器来自上述固定版本，保留原作者 MIT 许可。本仓库另提供实现、独立测试、实测数据和演示。
