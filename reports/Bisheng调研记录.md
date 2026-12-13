# Bisheng 编译器产物调研记录

**日期：** 2026-12-07  
**环境：** CANN 9.1.0，Bisheng clang 15.0.5，目标 `hiipu64-hisilicon-cce`，CPU `dav-c220-vec`

## 一句话结论

Bisheng 当前默认的 AscendC 编译路径不会直接给出可读汇编。机器码在 `.o` 里，但配套的 LLVM 工具不能反汇编 HiIPU 指令；编译器内部其实有 HiIPU Assembly Printer 和 machine IR 打印能力，只是正常 AscendC 驱动路径没有把它暴露出来。因此，不能把"拿到汇编"当成已经完成的前提，需要继续找内部导出入口，或者改用 `bishengir-compile` 的 HIVM MLIR 作为流水图输入。

## 实验 1：直接要汇编

```bash
ccec -S --cce-aicore-lang --cce-aicore-arch=dav-c220-vec ...
```

结果：

```text
error: unsupported option '-S' on device side
```

尝试 `bisheng -S`、`-x cce`、去掉 `--cce-aicore-only` 等组合，仍然失败。设备端驱动不接受 `-S`。

## 实验 2：保存编译中间文件

```bash
ccec -c -save-temps --cce-aicore-lang --cce-aicore-arch=dav-c220-vec ...
```

只得到：

```text
probe_kernel-cce-hiipu64-hisilicon-cce-dav-c220-vec.ccei
probe_kernel.o
```

`.ccei` 是预处理后的 CCE 源码，不是汇编；没有 `.s` 文件。加 `-fno-integrated-as` 也被忽略，加 `-fno-integrated-objemitter` 报目标不支持。

## 实验 3：反汇编 `.o`

```bash
llvm-objdump -d probe_kernel.o
```

输出：

```text
0000000000000000 <probe$local>:
       0: <not available>
       4: <not available>
```

GNU objdump：

```text
file format elf64-little
can't disassemble for architecture UNKNOWN!
```

`readelf -h` 显示机器类型为 `0x1029`，对象是 `elf64-hiipu`；`.text` 有 0x644 字节，`nm` 能看到 `probe`、`probe$local` 等符号，但工具链没有 HiIPU 反汇编器。

## 实验 4：查看真实 cc1 命令

```bash
CC_PRINT_OPTIONS=1 CC_PRINT_OPTIONS_FILE=cc1cmd.txt ccec -c ...
```

得到完整的前端命令，关键参数包括：

```text
-cc1
-triple hiipu64-hisilicon-cce
-fcce-is-aicore
-target-cpu dav-c220-vec
-include __clang_cce_runtime_wrapper.h
-mllvm -cce-aicore-misched ...
-mllvm -cce-aicore-ldst-scheduling ...
-mllvm -cce-aicore-sync-inst=off ...
```

这说明 AscendC 的调度信息在编译器里是存在的，只是最终没有以文本形式留下来。

## 实验 5：机器 IR 能不能打出来

对普通标量 C++ 函数，用内部 cc1 调用：

```bash
bisheng -cc1 -triple hiipu64-hisilicon-cce -O2 -emit-obj \
  -mllvm -print-after-isel tiny.cpp -o tiny.o
```

stderr 真的输出了机器指令：

```text
# After Instruction Selection:
# Machine code for function foo:
bb.0.entry:
  liveins: $x0
  %0:int64regs = COPY $x0
  %1:int64regs = IMOV64ri 1
  %2:int64regs = nsw ADDi64rr %0:int64regs, killed %1:int64regs
  $x0 = COPY %2:int64regs
  Return implicit $x0
```

这说明 Bisheng 的 LLVM 后端有 HiIPU 机器指令打印器，`-print-after-isel` 在普通模式下可用；`bisheng -cc1 --help-hidden` 也能看到：

```text
--print-after-isel
--print-machine-bfi
--print-after-all
--cce-aicore-misched
--cce-aicore-ldst-scheduling
--cce-aicore-sync-bar-all
```

## 实验 6：AscendC 模式下的限制

真实 AscendC 编译必须带：

```text
-fcce-is-aicore
```

在这个模式下，`-mllvm -print-after-isel` 返回：

```text
error: unsupported option '-print-after'
```

同一命令下的 `-mllvm -print-machine-bfi` 可以通过，说明不是所有 LLVM 选项都被禁止，而是 `print-after` 这一类选项被 AICore 模式或其前端屏蔽了。

因此当前结论是：

```text
普通 cc1 模式：能打机器 IR
AscendC/AICore 模式：能编译，但 print-after 被挡住
```

这不是"完全没有汇编能力"，而是"有后端打印能力，但正常 AscendC 路径没有开放入口"。


## 实验 7：更高层的 BiShengIR/HIVM

CANN 里还有：

```text
bishengir-compile
bishengir-opt
```

它们使用 MLIR 和 HIVM dialect，支持：

```text
--save-temps=<dir>
--mlir-print-ir-after-all
--bishengir-print-ir-after=<pass>
--mlir-print-ir-before-all
```

`bishengir-opt` 的 dialect 列表包含 `hivm`；`bishengir-compile` 内部还会生成：

```text
hivm_BARRIER
hivm_SET_FLAG_REG
hivm_WAIT_FLAG_REG
hivm.MOV.UB.TO.OUT
hivm.MOV.OUT.TO.UB
hivm.ND.DMA.OUT.TO.UB
```

这些刚好对应流水图需要的东西：

- 搬运方向；
- UB/OUT 缓冲；
- 同步和 flag；
- barrier；
- block 级划分；
- 可能的 pipeline 调度。

所以下一步不应该只盯着最终汇编，而应该优先拿 HIVM MLIR。它比汇编更接近调度层，也比汇编更适合自动构图。

## 现在的判断

### 能确定的事

1. 默认 `ccec` 不提供 `.s`。
2. `.o` 有机器码，但当前工具不能反汇编。
3. 编译器内部有机器指令打印器和 HiIPU Assembly Printer。
4. 普通 C++ 模式能打印 machine IR；AscendC 模式暂时被 `-fcce-is-aicore` 限制。
5. 更高层的 `bishengir-compile`/HIVM MLIR 是更可行的流水图来源。

### 不能直接下结论的事

- 不能因为 `-S` 失败就断言 Bisheng 没有汇编能力；内部确实有 ASM printer。
- 也不能因为 machine IR 能打印，就认为它足够预测 msprof；还缺 latency、queue、cache、tiling 和运行时调度。
- 还需要确认 `ccec` 是否能把 AscendC 降成 HIVM MLIR，以及 `--save-temps` 能否保留这些阶段。

## 下一步实验

1. 给 `bishengir-compile` 准备一个最小 HIVM MLIR，验证 `--save-temps` 和 `--mlir-print-ir-after-all` 的真实输出。
2. 检查 `ccec`/`bisheng` 是否有环境变量或隐藏选项能把 CCE 前端接到 BiShengIR，而不是直接生成 `.o`。
3. 尝试用 `CC_PRINT_OPTIONS` 抓到的完整 cc1 命令，替换 `-include` 的 wrapper、去掉 `-fcce-is-aicore` 后，看是否能让 AscendC 源码在普通模式下通过 `-print-after-isel`。
4. 对同一个 VectorAdd kernel 同时保存 `.ccei`、`.o`、HIVM MLIR（如果能拿到）和 msprof 数据，建立一一对应关系。
5. 用 `-mllvm -print-machine-bfi`、`--print-after-isel` 和 `hivm` 的 sync/barrier/dma 信息，构建第一版 `Schedule Graph`。

## 说人话

Bisheng 现在像一个黑盒：它会把 CCE 源码变成机器码，但不给你看中间汇编；机器码的字节还在，工具却不认识这种架构。

不过黑盒里面有灯：普通 C++ 小函数能打印机器指令，说明打印器存在；AscendC 模式只是把灯关上了。更靠上的 HIVM MLIR 层还有搬运、同步、barrier 和 buffer 信息，这些比汇编更适合画流水图。

所以这条线要继续走，但方向要改成：

```text
先拿 HIVM MLIR
再用 machine IR 补指令级顺序
最后用 msprof 校准等待和缓存
```

单纯追 `.s` 文件，不是最高优先级的入口。


## 公开网络资料核对

这一轮不再只靠本地试验，查了 GitHub 和论文数据库，找到以下直接相关的公开资料。

### GitHub 1：uni3sim 的 910B ISA 解码记录

链接：

```text
https://github.com/thu-nics/uni3sim/blob/main/microbench/ascend_910b/operators/flash_attn/isa_differential_decoding/README.md
```

它的结论和我们的实测一致：

- CANN 8.5.1 没有 AI-core 指令解码器；
- `llvm-objdump` 注册了 `hiipu64` 目标，但每条指令都显示 `<not available>`；
- `msobjdump` 只能看 fatbin/ELF 结构；
- `msdebug` 能解析地址，但 mnemonics 为空；
- `ccec -S` 返回 `unsupported option '-S'`。

它还给出了一种替代方法：编译两个只差循环展开次数的 kernel，对比机器码字频，反推出某类指令的编码。这个办法只能恢复指令类别，不能恢复完整汇编，也不能给出等待和缓存。


### GitHub 2：DeepJIT 的 Ascend assembly dump

链接：

```text
https://github.com/deepseek-ai/DeepJIT
```

源码里的 Ascend 后端在 dump assembly 时：

- AICPU 使用 `-S`；
- AICore 使用 `-save-temps`。

这说明公开工具也把 `-save-temps` 当作 Ascend 侧的中间产物入口，但 AICore 实际拿到的主要是预处理文件和对象文件，不是可读 `.s`。

### GitHub 3：官方 AscendNPU-IR

链接：

```text
https://github.com/Ascend/AscendNPU-IR
```

这是公开的 BiShengIR / AscendNPU-IR 源码。它的 VecAdd 示例直接使用 MLIR：

```text
bishengir/test/Integration/HIVM/VecAdd/add.mlir
```

示例中的 IR 包含：

```text
hivm.hir.load
hivm.hir.vadd
hivm.hir.store
hivm.hir.set_flag
hivm.hir.wait_flag
hivm.hir.pipe_barrier
```

这说明 Bisheng 的公开编译模型是：

```text
高层 IR -> HIVM 调度 IR -> 机器码
```

而不是：

```text
C 源码 -> 可读汇编 -> 机器码
```


我用该示例做了离线编译，在 `--save-temps` 目录里拿到了 `module.hivm.opt.mlir`。里面有目标设备的资源参数：

```text
AI_CORE_COUNT = 20
VECTOR_CORE_COUNT = 40
UB_SIZE = 1572864
L1_SIZE = 4194304
L0A_SIZE = 524288
L0B_SIZE = 524288
L0C_SIZE = 1048576
```

这比汇编更直接地回答了核心、搬运、同步和缓冲区大小的问题。


### GitHub 4：operator-visualizer

链接：

```text
https://github.com/UsernameFull/operator-visualizer
```

这是一个已经存在的 Ascend 时间线查看器，能看：

- 指令时间线；
- 源码映射；
- 片上内存搬运；
- 真机 PMU；
- 等待和冲突指标。

它的 TODO 里明确写着支持 AscendC / CatLASS 算子采集。这说明我们的可视化方向有现成参考，也有缺口。

### GitHub 5：cann-api-explorer

链接：

```text
https://github.com/Cryspia/cann-api-explorer
```

它使用 cannsim / CAModel 做无 NPU 的 AscendC 仿真，能记录指令数和执行时间。适合做静态预测和真实 msprof 之间的中间校准。

### GitHub 6：msprof-analyze

链接：

```text
https://github.com/Ascend/msprof-analyze
```

这是官方的 profiling 数据分析工具，用于消费、统计和诊断 msprof 数据，适合作为最终 ground truth 分析层。


## 公开论文核对

### 1. RaCUDA

```text
Modeling and Analyzing Evaluation Cost of CUDA Kernels
DOI: 10.1145/3434306
扩展版 DOI: 10.1145/3639403
```

它做的是静态资源上界分析，不是运行时间模拟。它把 CUDA 转成 CFG，给每条指令标资源成本，用抽象解释和线性规划求多项式上界。

可借鉴：CFG、成本语义、循环摘要、分支和访存建模。
不可直接照搬：它不建模 Ascend 的 MTE 队列、跨核同步和 UB bank。


### 2. NPUMeter

```text
NPUMeter: Automatic Operator Optimization for Ascend NPU with Accurate Analytical Performance Models
DOI: 10.1145/3820380
```

它直接面向 Ascend NPU，做解析性能模型和参数搜索。它证明 Ascend 算子可以用资源模型加参数搜索预测延迟。


### 3. NaviPerf

```text
NaviPerf: Architecture-Aware Performance Prediction for LLM Serving on Ascend NPUs
DOI: 10.1145/3860904.3860913
```

它在 Ascend 910B 上做架构感知的性能预测，把计算、权重存储、注意力状态和平台算子 profile 组合起来。它说明平台 profile 加架构参数是 Ascend 性能预测的可行路线。


### 4. LATTICE

```text
LATTICE: Constraint-Directed Scheduling, Memory Planning, and Pipeline Refinement for NPUs
arXiv: 2607.17422
```

它讨论 NPU 上的调度、内存规划和流水细化，和指令流水图任务很接近。它把调度顺序、内存生命周期和流水并行放在同一个约束系统里。


### 5. HGEMM 论文

```text
Efficient Low-Precision GEMM on Ascend NPU:
Pipeline Scheduling, Tiling, and Memory Optimization
DOI: 10.3390/computers15010039
```

它研究 Ascend NPU 上的流水调度、tiling 和内存优化，适合作为后续 MatMul 阶段的结构参考。


### 6. Uni3Sim

```text
Uni3Sim: Simulation for LLM Serving at Scale
DOI: 10.1109/LCA.2026.3752142
```

它用分析模型组合计算、内存和互联时间线，适合参考其分层建模方式。


## 网络调研后的修正结论

1. 不是只有我们遇到这个问题。公开仓库 uni3sim 也明确记录：CANN 没有 AI-core 指令解码器，llvm-objdump 对 hiipu64 打印 `<not available>`。
2. 公开工具 DeepJIT 也把 AICore 的 dump assembly 实现为 `-save-temps`，不是 `-S`。这和我们的观察一致。
3. 官方 AscendNPU-IR 已经把高层调度信息放在 HIVM MLIR 里，包括 load、vadd、store、set_flag、wait_flag、pipe_barrier 和目标设备资源参数。
4. 所以任务 1 的正确入口不是最终 `.s`，而是 HIVM MLIR。汇编最多补充指令顺序，无法单独给出等待、缓存和队列状态。


5. 现有工具 operator-visualizer 已经能看指令时间线、源码映射、片上搬运和 PMU，但 AscendC 支持还在 TODO。我们的工具可以借鉴它，而不是从零画时间线。
6. cannsim/CAModel 可以作为无 NPU 的中间验证层，msprof-analyze 作为最终真机分析层。
