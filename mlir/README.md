# AscendC MLIR 垂直切片

当前版本把多 tile 向量加法写成 MLIR，使用 `scf.for`、`scf.if`、`arith` 和 `func.call` 表达控制流、数据流和内存访问。

工具从同一份 MLIR 生成：

- 代价估算 JSON；
- AscendC 代码骨架；
- 串行版和队列流水版两种调度。

## 目录

- `examples/vector_add.mlir`：串行参考调度；
- `examples/vector_add_pipeline.mlir`：TQue 流水调度；
- `tools/ascendc-mlir-opt.cpp`：MLIR 解析、代价分析、代码生成；
- `run_tests.sh`：MLIR 验证、代价输出和代码结构检查。

## 构建

需要 MLIR 21。

```text
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DMLIR_DIR=/usr/lib/llvm-21/lib/cmake/mlir -DLLVM_DIR=/usr/lib/llvm-21/lib/cmake/llvm
cmake --build build --parallel 2
```

## 运行

```text
./build/ascendc-mlir-opt examples/vector_add.mlir --n=130000 --cost=cost.json --code=kernel.cpp
./build/ascendc-mlir-opt examples/vector_add_pipeline.mlir --n=130000 --cost=cost_pipeline.json --code=kernel_pipeline.cpp
```

`--n` 是运行时向量长度。MLIR 里的 `%n` 是函数参数，不需要为每个长度重新编译。

## 当前 IR 约定

内存空间编码：

- `memref<..., 1>`：GM，对应 HBM 提供的设备内存；
- `memref<..., 2>`：UB，片上暂存区。

调用约定：

```text
ascend.copy_gm_to_ub(gm, ub, gm_offset, ub_offset, count)
ascend.copy_ub_to_gm(gm, ub, ub_offset, gm_offset, count)
ascend.add(ub, offset_a, offset_b, offset_c, count)
ascend.add_tiles(ub_a, ub_b, ub_c, count)
ascend.sync()
```

函数属性：

```text
ascendc.kernel = "vector_add"
ascendc.tile_elems = 4096
ascendc.blocks = 8
ascendc.mode = "serial" 或 "pipeline"
```

## 当前结果

`run_tests.sh` 在 `n = 130000` 时输出两种估算：

- 串行版：约 5.45 微秒；
- 流水版：约 5.08 微秒。

代价参数已在 Ascend 910B3 上用 msopgen + ACL 实测校准。详细数据见：

```text
hardware-studio/calibration/RESULTS.md
hardware-studio/calibration/measurements.csv
```

在 `N = 1048576` 时：实测串行约 13.1 微秒，模型 12.8 微秒；实测流水约 10.1 微秒，模型 9.8 微秒。

流水版代码会生成 `TQue`、`EnQue` 和 `DeQue`，并在循环前预取第 0 块、循环中预取下一块；串行版生成 `DataCopy/Add + PipeBarrier<PIPE_ALL>`。

## 限制

- 代价模型已经在单台 910B3、单 dtype、单 tile 上校准；其他形状和算子还需要补测；
- 流水版已经实现 A/B 的预取和 TQue 队列；C 还没有做输出双缓冲；实测在 1M 元素时约快 23%；
- 校准用的 host 侧 `aclrtMalloc`、输入输出拷贝和 ACL 启动代码已写入 `hardware-studio/calibration/`，但还没有接回 GUI 生成流程；
- 已经用 CANN 9.2.2 在远端 910B3 上编译并运行校准 kernel；GUI 生成的代码还没有接同一构建流程；
- 目前使用标准 MLIR 操作加 `ascend.*` 调用，尚未定义自定义方言。

## 生成代码回测

生成流水代码已通过 `--operator-wrapper` 接入 msopgen VectorAdd 工程，并在 910B3 上运行；1M 元素实测约 9.97 us，模型 9.805 us。

生成串行代码也能运行，但当前使用 TBuf + PipeBarrier，1M 元素实测约 23.84 us，明显慢于校准用 TQue 串行 kernel（13.1 us）。串行代码生成器需要改成 TQue 串行版本，才能与代价模型对齐。
