# 代价模型校准

## 已完成

已在远端 Ascend 910B3（CANN 9.2.2）上完成多 tile 向量加法的串行/流水校准。

- 实测数据：`measurements.csv`
- 校准报告：`RESULTS.md`
- 串行 kernel：`vector_add_serial.cpp`
- 流水 kernel：`vector_add_pipeline.cpp`
- ACL benchmark：`vector_add_bench.cpp`
- 远端操作脚本：`remote_exec.py`、`remote_copy.py`、`build_host.sh`、`run_bench.sh`

## 关键结果

在 `N = 1048576`、8 个 block、tile = 4096 时：

```text
实测串行 13.109 us，模型 12.836 us，误差 -2.08%
实测流水 10.093 us，模型 9.805 us，误差 -2.85%
```

全数据点平均绝对误差约 8.2%；大部分误差来自小 N 的启动/队列固定开销和 262144 点的一次异常波动。

## 连接方式

远端脚本通过跳板机连接，密码只从环境变量读取：

```powershell
[Environment]::SetEnvironmentVariable("ASCEND_RUNNER_PASSWORD", "<跳板机密码>", "User")
```

校准只使用隔离目录：

```text
/workspace/ascendc_viz_calib
```

没有修改 `/root/ascendc-viz-demo` 或 `/workspace` 中的其他项目。

## 已校准参数

```text
blocks = 8
launch_overhead_us = 4.4
MTE2 per-block bandwidth = 194 GB/s
MTE3 per-block bandwidth = 346 GB/s
Vector per-block bandwidth = 346 GB/s
```

模型公式：

```text
串行 = launch + sum(资源时间) / blocks
流水 = launch + max(MTE2, MTE3, Vector) / blocks
```

## 注意

- 当前只校准了单个设备、单个 dtype、单个 tile 大小和向量加法；
- 262144 点的模型误差最大，后续应增加重复次数并用 profiler 的 task duration 交叉验证；
- 流水版只对 A/B 做了双缓冲，C 输出还是单缓冲。
