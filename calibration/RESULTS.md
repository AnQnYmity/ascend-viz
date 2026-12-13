# 代价模型校准结果

## 环境

- 设备：Ascend 910B3，SoC 配置 `ascend910_93`
- CANN：9.2.2
- 设备编号：0
- 编译单元：8 个 block
- tile：4096 个 float（16KB）
- 每个数据点：预热 5 次，计时 30 次；重复 3 轮，取中位数

远端只使用隔离目录：

```text
/workspace/ascendc_viz_calib
```

没有修改 `/root/ascendc-viz-demo` 或 `/workspace` 中的其他项目。

## 测量结果

| 模式 | N | 实测中位数 / us | 模型 / us | 误差 |
|---|---:|---:|---:|---:|
| 串行 | 4096 | 4.908 | 4.433 | -9.68% |
| 串行 | 16384 | 4.839 | 4.532 | -6.34% |
| 串行 | 65536 | 5.011 | 4.927 | -1.68% |
| 串行 | 262144 | 5.165 | 6.509 | +26.02% |
| 串行 | 1048576 | 13.109 | 12.836 | -2.08% |
| 流水 | 4096 | 4.955 | 4.421 | -10.78% |
| 流水 | 16384 | 4.674 | 4.484 | -4.07% |
| 流水 | 65536 | 4.919 | 4.738 | -3.68% |
| 流水 | 262144 | 4.997 | 5.751 | +15.09% |
| 流水 | 1048576 | 10.093 | 9.805 | -2.85% |

平均绝对误差约 8.2%。大 N 的串行和流水误差都在 3% 以内；262144 点存在明显噪声或模型分段误差。

## 拟合参数

当前 MLIR 代价模型使用：

```text
blocks = 8
launch_overhead_us = 4.4
MTE2 per-block bandwidth = 194 GB/s
MTE3 per-block bandwidth = 346 GB/s
Vector per-block bandwidth = 346 GB/s
copy/vector latency = 0（折叠进 launch 和斜率）
branch/loop overhead = 0（折叠进 launch 和斜率）
```

模型公式：

```text
串行 = launch + sum(资源时间) / blocks
流水 = launch + max(MTE2, MTE3, Vector) / blocks
```

## 重要结论

- 校准 kernel 已经在真实 910B3 上编译、运行并通过 checksum 验证。
- 8 个 block 的并行度必须进入模型；单 block 模型会高估约 8 倍。
- 原先把 `copyLatency=200ns` 每条 DataCopy 累加，导致模型高估严重；校准后把微操作开销折叠进 launch/斜率。
- 校准用流水 kernel 在 1M 元素时实测约 10.1us，串行约 13.1us，约有 23% 提升。
- 小 N 主要受 launch/队列固定开销支配，模型误差更大。
- 262144 点当前误差最大，后续应增加重复次数并用 profiler 的 kernel task duration 交叉验证。

## 数据文件

完整数据见 `measurements.csv`。

复现用源码：

```text
vector_add_serial.cpp
vector_add_pipeline.cpp
vector_add_bench.cpp
```

## 生成代码回测

把 `ascendc-mlir-opt` 生成的代码通过 `--operator-wrapper` 包进 msopgen 的 VectorAdd 工程，在远端 910B3 上编译和运行。

- 生成流水代码：1M 元素实测约 9.97 us，模型约 9.805 us，checksum 通过。
- 生成串行代码：1M 元素实测约 23.84 us，模型约 12.84 us，checksum 通过。

生成串行代码明显慢于校准用手写串行 kernel。原因是当前串行代码生成使用 TBuf 和 PipeBarrier，而校准用手写串行 kernel 使用 TQue/EnQue/DeQue。模型拟合的调度与实际串行生成代码还不一致，串行生成器需要改成 TQue 串行版本。

生成文件：`generated_serial_operator.cpp`、`generated_pipeline_operator.cpp`。
