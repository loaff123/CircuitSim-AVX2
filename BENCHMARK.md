# CPU measurements / 数字电路仿真实测

**All 54 outputs matched.** Each process returned 4,096 digests. All nine median ratios exceeded 1, with a geometric mean of **1.648×**. The reference targets of 12× for chains and multipliers and 8× for register files were missed. This local comparison excludes the seven hidden cases and cannot establish an official score.

[Native measurements](results/full.json) · [First baseline check](results/baseline.json) · [Candidate check](results/quick.json) · [Independent rebuild](results/rebuild.json) · [Test log](results/differential.txt) · [Control experiment](results/control.json) · [中文分析](#中文分析)

## Three interleaved pairs / 三轮交错计时

All times are milliseconds, in occurrence order within each program. B is the supplied baseline and C is `solution.cpp`. Odd cases used B C / C B / B C. Even cases reversed that order. The ratio divides the two medians. Every output was compared in full against the corresponding expected file after CRLF normalization.

| Case / 电路 | 输出 | B · 1 / 2 / 3 | B 中位数 | C · 1 / 2 / 3 | C 中位数 | 加速比 |
|---|---|---:|---:|---:|---:|---:|
| 1 · Chain 64 / 深链 | PASS | 4533.890 / 5258.139 / 5030.772 | 5030.772 | 2957.495 / 3045.523 / 3243.933 | 3045.523 | 1.652× |
| 2 · Chain 12 / 深链 | PASS | 5133.018 / 5504.206 / 3752.963 | 5133.018 | 1997.563 / 1153.324 / 1340.447 | 1340.447 | 3.829× |
| 3 · Chain 600 / 深链 | PASS | 3572.126 / 3346.802 / 3286.723 | 3346.802 | 2104.041 / 2101.376 / 2409.622 | 2104.041 | 1.591× |
| 4 · 16×16 / 乘法器 | PASS | 3560.411 / 3619.273 / 3727.329 | 3619.273 | 2589.227 / 2095.166 / 2100.523 | 2100.523 | 1.723× |
| 5 · 8×8 / 乘法器 | PASS | 3951.358 / 4075.833 / 3952.737 | 3952.737 | 3141.480 / 2893.851 / 2979.381 | 2979.381 | 1.327× |
| 6 · 32×32 / 乘法器 | PASS | 3822.881 / 3790.436 / 3899.765 | 3822.881 | 2329.658 / 2103.299 / 2081.257 | 2103.299 | 1.818× |
| 7 · 128×32 · 16W / 寄存器堆 | PASS | 3731.258 / 3691.447 / 3966.577 | 3731.258 | 2829.271 / 2669.003 / 2775.191 | 2775.191 | 1.345× |
| 8 · 64×64 · 8W / 寄存器堆 | PASS | 3706.594 / 3714.648 / 4446.897 | 3714.648 | 2845.659 / 3251.691 / 3505.524 | 3251.691 | 1.142× |
| 9 · 256×16 · 24W / 寄存器堆 | PASS | 3782.052 / 3729.903 / 3462.810 | 3729.903 | 2670.260 / 3168.290 / 2490.495 | 2670.260 | 1.397× |

The chain label gives the recent-gate window. W counts write ports. Each input has 64 primary inputs, 8,192 flip-flops, 500,000 gates, 64 outputs, 4,096 stimulus streams and 512 cycles.

- 19 December 2026, Windows 11 Pro build 26200, Ryzen 5 5600GT, 6 cores / 12 logical processors, 16 GB DDR4. G++ 16.1.0, WinLibs UCRT POSIX r4. Both programs use `-O2 -std=c++20 -march=native -fopenmp`, processors 0–11, inherited priority, `OMP_NUM_THREADS=12`. The solution launches at most eight workers for 4,096 stimuli, each handling two 256-bit packs. No scheduling changes inside the solution.
- The unchanged grader times one complete call, including traversal, simplification, native code generation, thread work, hashing and cleanup. File parsing, sample warm-up and printing are outside the timer. Fresh process per run, 60-second process limit. No other benchmark was launched concurrently by this project. Ordinary desktop activity was uncontrolled.
- Solution SHA-256 `997f74de4fde9fee98aa393c68766a2e78140b6cfb0288d586b68d7a577a6e2f`
- Local baseline binary SHA-256 `82715b04f732e8fdc2c4a37631c7f3ff924e5ecba4fe12966a867e424381a0af`

## What changed the cost

[Graph inspection](results/layout.csv) found all 500,000 gates reachable from the union of output and D pins in every case. The chain with a 12-gate window shrank to 408,879 gates after Boolean simplification. Its emitted code occupied 2.70 MB, versus 7.56 MB for the 600-gate window. The multiplier cases kept at least 495,627 gates. Register files included 306,865–366,328 MUX gates and produced 8.61–9.29 MB of code. These counts suggest differences in instruction traffic and reuse. Hardware cache misses were not measured. The family geometric means were **2.159×**, **1.608×** and **1.290×** respectively.

### Register allocation experiment

The same source was rebuilt with `-DSIM_SPILL_ALL` to force all live gate results into memory at every gate boundary. The normal build keeps recently used inputs in YMM registers, reuses MUX selectors and spills when needed. This changes generated instructions and memory traffic together. Each side ran twice with reversed order for the second pair. All 12 outputs matched. This small comparison estimates the combined effect, with no claim of statistical significance.

| Case | Forced stores · ms | Normal · ms | Ratio of medians |
|---|---:|---:|---:|
| 1 | 4037.863 / 3860.542 | 2361.739 / 2841.307 | 1.518× |
| 4 | 3355.450 / 4021.388 | 2548.005 / 2847.217 | 1.367× |
| 7 | 4570.251 / 5324.697 | 3391.467 / 3826.507 | 1.371× |

### Correctness checks

The scalar oracle recursively evaluates single bits. Fixed-seed DAGs are shuffled before testing. For cycle inspection the harness exposes each signal as the sole output and XORs the returned digests for consecutive prefixes. The difference must be zero for a low bit or exactly `mix64(t)` for a high bit. The test checks that this weight is nonzero. Final multi-output digests are checked separately.

The example uses `x = PI0`, `s = PI1`, `p = A XOR x`, `q = s ? p : B`. Outputs are [A, B, p, q] and D inputs are [q, A]. With seed 215 and stimulus 0, SplitMix64 starts at `e65f073cd2135179` and emits `b18636313c003ca3`. Both low bits are 1. Starting from 00, p and q are both 1. The first contribution is `mix64(2) XOR mix64(3) = 8a53213ac796d923`. The next state is 10. At cycle 1, s selects B and the next state is 01. [All 16 frames](results/feedback.csv) end at `c775796315c95b2a`.

## 中文分析

本机验收共 54 次计时运行，基线和优化版各 27 次，每次核对 4,096 行摘要，失败样本为零。上表 B 是基线，C 是最终实现，单位均为毫秒。奇数组按 BC、CB、BC 顺序运行，偶数组反转。先分别取三次中位数，再相除。每轮独立启动，计时包含预处理和返回前的清理。系统使用 Windows 11 专业版，Ryzen 5 5600GT 六核十二线程，G++ 16.1.0。双方限制在逻辑处理器 0–11，OpenMP 上限为 12，本实现按激励分成 8 个工作任务。没有改动程序优先级。

### 为什么三类电路差别大

- **深链**的几何平均加速比为 2.159 倍。第 2 组的最近 12 门窗口中，常量和重复输入等化简把 50 万个门降到 408,879 个。第 3 组只减少了 4,590 个门。两组的指令大小分别为 2.70 MB 和 7.56 MB。第 2 组相对收益最大，同时波动也很明显，三次优化版耗时在 1,153–1,998 毫秒之间。
- **阵列乘法器**为 1.608 倍。化简后仍有约 49.6 万至 49.9 万个门。这里主要沿用通用门级算法，保留中间值可减少重复访存。没有把一段电路直接当作整数乘法，内部进位等信号仍可被其他门或触发器读取。
- **寄存器堆**为 1.290 倍。每组有 30 万以上的 MUX。选择信号已在寄存器中且两条支路的反相标志相同时，用两次掩码操作和一次 OR 完成选择，否则用条件异或并修正极性。指令大小在 8.61–9.29 MB 之间。更大的指令流和数据访问量可能限制收益，这里没有硬件缓存计数器证据。
- **有对照的实验**见上方第二张表。只改变是否在每个门之后把活跃结果写回内存，三类各抽一组，每组两对交错运行。保留寄存器中间值的收益分别为 1.518、1.367、1.371 倍。这个改动也会影响生成的指令总量，不能把全部差异归给某一级缓存。
- **没有采用的方案**包括增加每个任务的激励数，以及把门编码成统一的掩码解释指令。初版将单任务宽度从 512 增加至 4,096 后，工作任务从八个降为一个，样例 1 的单次时间由 2,846 毫秒升至 6,940 毫秒。统一掩码解释版每步需要四个源操作数，三组单次快测均比初版慢。这些探索数据仅用于选择方向。前台应用负载没有隔离，不混入三轮结果。

### 逐周期检查和边界

先用旧状态求门值，采样后同步更新。示例第 0 周期的输入低两位都是 1，初态 00，得到 p=1、q=1，四位输出 0011。手算摘要是 `975835de1c9756ce XOR 1d0b14e4db018fed = 8a53213ac796d923`。下一状态为 10，若先改写 A 再读取 A，B 会被错误地写成 1。第 1 周期选择另一条 MUX 支路，状态变为 01。

独立标量程序和优化版分别计算。对拍把每个信号单独接到输出端，比较相邻仿真前缀的摘要异或，逐位恢复各周期信号。默认路径和强制通用路径各验证 217 个用例、651 次多输出调用、12,552 次单信号前缀调用和 757,116 个比特。覆盖八种门、乱序编号、常量、直接输出、重复扇入、未用门、触发器交换、零门、跨批次及同进程切换线程数。未发现不一致。七组隐藏输入未运行，三类均未达到 12、12、8 倍参考值。不能据此得出官方得分。

### Rebuild the layout counts / 复核结构数据

```powershell
g++ -O2 -std=c++20 -march=native -fopenmp tests/inspect.cpp -o inspect.exe
Push-Location .\数据
..\inspect.exe @(Get-ChildItem inputs -Name | Sort-Object | ForEach-Object { "inputs/$_" })
Pop-Location
```

[Reproduction commands / 复测命令](README.md#reproduce)
