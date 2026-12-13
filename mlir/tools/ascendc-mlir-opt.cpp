#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/MemRef/IR/MemRef.h"
#include "mlir/Dialect/SCF/IR/SCF.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace mlir;
using namespace llvm;

namespace {

struct HardwareConfig {
    // Calibrated on Ascend 910B3, 2026-12-07. Bandwidth is per participating
    // block; the model divides total work by the launch block count.
    double mte2BandwidthGBps = 194.0;
    double mte3BandwidthGBps = 346.0;
    double vectorBandwidthGBps = 346.0;
    double copyLatencyNs = 0.0;
    double vectorLatencyNs = 0.0;
    double syncNs = 0.0;
    double branchNs = 0.0;
    double loopOverheadNs = 0.0;
    double launchOverheadNs = 4400.0;
    int blocks = 8;
};

struct Cost {
    double ns = 0.0;
    double bytes = 0.0;
    double elements = 0.0;
    double mte2Ns = 0.0;
    double mte3Ns = 0.0;
    double vecNs = 0.0;
    double syncNs = 0.0;
    double branchNs = 0.0;
    double loopNs = 0.0;

    void add(const Cost& other, double scale = 1.0) {
        ns += other.ns * scale;
        bytes += other.bytes * scale;
        elements += other.elements * scale;
        mte2Ns += other.mte2Ns * scale;
        mte3Ns += other.mte3Ns * scale;
        vecNs += other.vecNs * scale;
        syncNs += other.syncNs * scale;
        branchNs += other.branchNs * scale;
        loopNs += other.loopNs * scale;
    }

    void scale(double factor) {
        ns *= factor;
        bytes *= factor;
        elements *= factor;
        mte2Ns *= factor;
        mte3Ns *= factor;
        vecNs *= factor;
        syncNs *= factor;
        branchNs *= factor;
        loopNs *= factor;
    }
};

class CostAnalyzer {
public:
    CostAnalyzer(func::FuncOp kernel, int64_t runtimeN, HardwareConfig hw)
        : kernel(kernel), nValue(runtimeN), hw(hw) {
        auto funcType = kernel.getFunctionType();
        for (unsigned i = 0; i < funcType.getNumInputs(); ++i) {
            if (isa<IndexType>(funcType.getInput(i))) nArg = static_cast<int>(i);
        }
        if (auto attr = kernel->getAttrOfType<IntegerAttr>("ascendc.tile_elems"))
            tileElems = attr.getInt();
        if (auto attr = kernel->getAttrOfType<StringAttr>("ascendc.mode"))
            mode = attr.getValue().str();
        if (auto attr = kernel->getAttrOfType<IntegerAttr>("ascendc.blocks"))
            blocks = attr.getInt();
        if (nArg >= 0) env[kernel.getArgument(static_cast<unsigned>(nArg))] = nValue;
        entryBlock = &kernel.getBody().front();
    }

    Cost run() {
        return analyzeBlock(kernel.getBody().front(), env);
    }

    int64_t getTileElems() const { return tileElems; }
    const std::string& getMode() const { return mode; }
    int getBlocks() const { return blocks; }
    const HardwareConfig& getHardware() const { return hw; }
    const std::vector<std::string>& getWarnings() const { return warnings; }

private:
    func::FuncOp kernel;
    Block* entryBlock = nullptr;
    int nArg = -1;
    int64_t nValue = 0;
    int64_t tileElems = 4096;
    std::string mode = "serial";
    int blocks = 8;
    HardwareConfig hw;
    llvm::DenseMap<Value, int64_t> env;
    mutable std::vector<std::string> warnings;

    std::optional<int64_t> eval(Value value, const llvm::DenseMap<Value, int64_t>& localEnv) const {
        auto found = localEnv.find(value);
        if (found != localEnv.end()) return found->second;
        if (auto arg = dyn_cast<BlockArgument>(value)) {
            if (arg.getOwner() == entryBlock) {
                if (static_cast<int>(arg.getArgNumber()) == nArg) return nValue;
                return 0;
            }
            return std::nullopt;
        }
        Operation* op = value.getDefiningOp();
        if (!op) return std::nullopt;
        if (auto constant = dyn_cast<arith::ConstantIndexOp>(op)) return constant.value();
        if (auto constant = dyn_cast<arith::ConstantIntOp>(op)) return constant.value();

        auto operand = [&](unsigned index) -> std::optional<int64_t> {
            if (index >= op->getNumOperands()) return std::nullopt;
            return eval(op->getOperand(index), localEnv);
        };
        auto binary = [&](auto fn) -> std::optional<int64_t> {
            auto lhs = operand(0);
            auto rhs = operand(1);
            if (!lhs || !rhs) return std::nullopt;
            return fn(*lhs, *rhs);
        };

        StringRef name = op->getName().getStringRef();
        if (name == "arith.addi") return binary([](int64_t a, int64_t b) { return a + b; });
        if (name == "arith.subi") return binary([](int64_t a, int64_t b) { return a - b; });
        if (name == "arith.muli") return binary([](int64_t a, int64_t b) { return a * b; });
        if (name == "arith.divui") return binary([](int64_t a, int64_t b) { return b == 0 ? 0 : a / b; });
        if (name == "arith.ceildivui") {
            return binary([](int64_t a, int64_t b) { return b == 0 ? 0 : (a + b - 1) / b; });
        }
        if (name == "arith.minsi" || name == "arith.minui") {
            return binary([](int64_t a, int64_t b) { return std::min(a, b); });
        }
        if (name == "arith.maxsi" || name == "arith.maxui") {
            return binary([](int64_t a, int64_t b) { return std::max(a, b); });
        }
        if (name == "arith.index_cast") return operand(0);
        return std::nullopt;
    }

    std::optional<bool> evalCondition(Value value, const llvm::DenseMap<Value, int64_t>& localEnv) const {
        Operation* op = value.getDefiningOp();
        if (!op) return std::nullopt;
        if (auto constant = dyn_cast<arith::ConstantIntOp>(op)) return constant.value() != 0;
        if (auto constant = dyn_cast<arith::ConstantOp>(op)) {
            if (auto intAttr = dyn_cast<IntegerAttr>(constant.getValue())) return intAttr.getInt() != 0;
        }
        if (auto cmp = dyn_cast<arith::CmpIOp>(op)) {
            auto lhs = eval(cmp.getLhs(), localEnv);
            auto rhs = eval(cmp.getRhs(), localEnv);
            if (!lhs || !rhs) return std::nullopt;
            switch (cmp.getPredicate()) {
                case arith::CmpIPredicate::eq: return *lhs == *rhs;
                case arith::CmpIPredicate::ne: return *lhs != *rhs;
                case arith::CmpIPredicate::slt: return *lhs < *rhs;
                case arith::CmpIPredicate::sle: return *lhs <= *rhs;
                case arith::CmpIPredicate::sgt: return *lhs > *rhs;
                case arith::CmpIPredicate::sge: return *lhs >= *rhs;
                case arith::CmpIPredicate::ult: return static_cast<uint64_t>(*lhs) < static_cast<uint64_t>(*rhs);
                case arith::CmpIPredicate::ule: return static_cast<uint64_t>(*lhs) <= static_cast<uint64_t>(*rhs);
                case arith::CmpIPredicate::ugt: return static_cast<uint64_t>(*lhs) > static_cast<uint64_t>(*rhs);
                case arith::CmpIPredicate::uge: return static_cast<uint64_t>(*lhs) >= static_cast<uint64_t>(*rhs);
            }
        }
        return std::nullopt;
    }

    int64_t callCount(func::CallOp call, const llvm::DenseMap<Value, int64_t>& localEnv) const {
        if (call.getNumOperands() == 0) return tileElems;
        if (auto count = eval(call.getOperand(call.getNumOperands() - 1), localEnv)) {
            if (*count > 0) return *count;
        }
        return tileElems;
    }

    Cost costCall(func::CallOp call, const llvm::DenseMap<Value, int64_t>& localEnv) const {
        Cost result;
        const StringRef callee = call.getCallee();
        const int64_t count = callCount(call, localEnv);
        const double bytes = static_cast<double>(count) * 4.0;

        if (callee.starts_with("ascend.copy_gm_to_ub")) {
            result.ns = hw.copyLatencyNs + bytes / hw.mte2BandwidthGBps;
            result.mte2Ns = result.ns;
            result.bytes = bytes;
            result.elements = static_cast<double>(count);
        } else if (callee.starts_with("ascend.copy_ub_to_gm")) {
            result.ns = hw.copyLatencyNs + bytes / hw.mte3BandwidthGBps;
            result.mte3Ns = result.ns;
            result.bytes = bytes;
            result.elements = static_cast<double>(count);
        } else if (callee == "ascend.add" || callee == "ascend.muls" || callee == "ascend.add_tiles") {
            result.ns = hw.vectorLatencyNs + bytes / hw.vectorBandwidthGBps;
            result.vecNs = result.ns;
            result.elements = static_cast<double>(count);
        } else if (callee == "ascend.sync") {
            result.ns = hw.syncNs;
            result.syncNs = result.ns;
        } else if (callee == "ascend.enqueue" || callee == "ascend.dequeue") {
            // Queue bookkeeping is modeled as a small fixed cost in v0.
            result.ns = 5.0;
        }
        return result;
    }

    Cost analyzeBlock(Block& block, llvm::DenseMap<Value, int64_t> localEnv) {
        Cost total;
        for (Operation& op : block) {
            if (auto call = dyn_cast<func::CallOp>(op)) {
                total.add(costCall(call, localEnv));
            } else if (auto forOp = dyn_cast<scf::ForOp>(op)) {
                auto lower = eval(forOp.getLowerBound(), localEnv);
                auto upper = eval(forOp.getUpperBound(), localEnv);
                auto step = eval(forOp.getStep(), localEnv);
                double tripCount = 1.0;
                if (lower && upper && step && *step > 0) {
                    tripCount = *upper > *lower
                        ? std::ceil(static_cast<double>(*upper - *lower) / static_cast<double>(*step))
                        : 0.0;
                } else {
                    warnings.push_back("loop trip count is symbolic; used 1 iteration");
                }
                Block& body = forOp.getRegion().front();
                llvm::DenseMap<Value, int64_t> firstEnv = localEnv;
                firstEnv[body.getArgument(0)] = 0;
                Cost firstBody = analyzeBlock(body, firstEnv);
                if (tripCount > 0.0) {
                    int64_t lastIv = *lower + (static_cast<int64_t>(tripCount) - 1) * *step;
                    llvm::DenseMap<Value, int64_t> lastEnv = localEnv;
                    lastEnv[body.getArgument(0)] = lastIv;
                    Cost lastBody = analyzeBlock(body, lastEnv);
                    if (tripCount > 1.0) total.add(firstBody, tripCount - 1.0);
                    total.add(lastBody);
                }
                Cost overhead;
                overhead.ns = hw.loopOverheadNs;
                overhead.loopNs = hw.loopOverheadNs;
                total.add(overhead, tripCount);
            } else if (auto ifOp = dyn_cast<scf::IfOp>(op)) {
                Cost thenCost;
                if (!ifOp.getThenRegion().empty()) thenCost = analyzeBlock(ifOp.getThenRegion().front(), localEnv);
                Cost elseCost;
                if (!ifOp.getElseRegion().empty()) elseCost = analyzeBlock(ifOp.getElseRegion().front(), localEnv);
                auto condition = evalCondition(ifOp.getCondition(), localEnv);
                if (condition) {
                    total.add(*condition ? thenCost : elseCost);
                } else {
                    // Both arms are counted so the estimate is conservative for
                    // a data-dependent branch.
                    total.add(thenCost);
                    total.add(elseCost);
                    warnings.push_back("symbolic branch: both arms counted");
                }
                Cost branch;
                branch.ns = hw.branchNs;
                branch.branchNs = hw.branchNs;
                total.add(branch);
            }
        }
        return total;
    }
};


class CodeGenerator {
public:
    CodeGenerator(func::FuncOp kernel, bool operatorWrapper, std::string operatorName,
                  std::string tilingHeader, std::string tilingStruct)
        : kernel(kernel), wrapper(operatorWrapper), operatorName(std::move(operatorName)),
          tilingHeader(std::move(tilingHeader)), tilingStruct(std::move(tilingStruct)) {
        parallelize = operatorWrapper;
        auto funcType = kernel.getFunctionType();
        for (unsigned i = 0; i < funcType.getNumInputs(); ++i) {
            if (isa<IndexType>(funcType.getInput(i))) nArg = static_cast<int>(i);
            if (auto memref = dyn_cast<MemRefType>(funcType.getInput(i))) {
                int space = memorySpace(memref);
                if (space == 1) {
                    gmArgs.push_back(static_cast<int>(i));
                } else if (space == 2) {
                    ubArgs.push_back(static_cast<int>(i));
                    int64_t elements = memref.hasStaticShape() ? memref.getNumElements() : 4096;
                    ubSizes.push_back(elements);
                }
            }
        }
        if (auto attr = kernel->getAttrOfType<IntegerAttr>("ascendc.tile_elems"))
            tileElems = attr.getInt();
    }

    std::string generate(int64_t runtimeN) {
        if (auto mode = kernel->getAttrOfType<StringAttr>("ascendc.mode")) {
            if (mode.getValue() == "pipeline") return generatePipeline(runtimeN);
        }
        return generateSerial(runtimeN);
    }

private:
    std::string generateSerial(int64_t runtimeN) {
        std::ostringstream out;
        out << "#include \"kernel_operator.h\"\n";
        if (wrapper) out << "#include \"" << tilingHeader << "\"\n";
        out << "using namespace AscendC;\n\n";
        out << "static __aicore__ inline uint32_t ceil_div_u32(uint32_t a, uint32_t b) { return (a + b - 1) / b; }\n";
        out << "static __aicore__ inline uint32_t min_u32(uint32_t a, uint32_t b) { return a < b ? a : b; }\n";
        out << "static __aicore__ inline uint32_t max_u32(uint32_t a, uint32_t b) { return a > b ? a : b; }\n\n";
        if (wrapper) {
            out << "static __aicore__ void generated_body(";
        } else {
            out << "extern \"C\" __global__ __aicore__ void " << kernel.getName().str() << "(";
        }
        bool first = true;
        for (unsigned i = 0; i < kernel.getNumArguments(); ++i) {
            Type type = kernel.getArgument(i).getType();
            if (auto memref = dyn_cast<MemRefType>(type)) {
                if (memorySpace(memref) == 1) {
                    if (!first) out << ", ";
                    out << "GM_ADDR arg" << i;
                    first = false;
                }
            } else if (isa<IndexType>(type)) {
                if (!first) out << ", ";
                out << "uint32_t " << (static_cast<int>(i) == nArg ? "n" : ("arg" + std::to_string(i)));
                first = false;
            }
        }
        out << ") {\n";

        llvm::DenseMap<Value, std::string> names;
        for (unsigned i = 0; i < kernel.getNumArguments(); ++i) {
            Value arg = kernel.getArgument(i);
            Type type = arg.getType();
            if (auto memref = dyn_cast<MemRefType>(type)) {
                if (memorySpace(memref) == 1) {
                    names[arg] = "arg" + std::to_string(i);
                } else if (memorySpace(memref) == 2) {
                    names[arg] = "ub";
                }
            } else if (isa<IndexType>(type)) {
                names[arg] = (static_cast<int>(i) == nArg ? "n" : ("arg" + std::to_string(i)));
            }
        }

        int gmIndex = 0;
        for (int argIndex : gmArgs) {
            Value arg = kernel.getArgument(static_cast<unsigned>(argIndex));
            auto memref = cast<MemRefType>(arg.getType());
            std::string base = "arg" + std::to_string(argIndex);
            out << "    GlobalTensor<float> " << base << "Gm;\n";
            out << "    " << base << "Gm.SetGlobalBuffer((__gm__ float*)" << base << ", n);\n";
            ++gmIndex;
        }

        if (!ubArgs.empty()) out << "    TPipe pipe;\n";
        for (size_t ubIndex = 0; ubIndex < ubArgs.size(); ++ubIndex) {
            int64_t elements = ubSizes[ubIndex];
            out << "    TBuf<TPosition::VECCALC> ubBuf;\n";
            out << "    pipe.InitBuffer(ubBuf, " << elements << " * sizeof(float));\n";
            out << "    LocalTensor<float> ub = ubBuf.Get<float>(" << elements << ");\n";
        }

        printBlock(kernel.getBody().front(), 1, names, out);
        out << "}\n";
        appendWrapper(out);
        return out.str();
    }

    std::string generatePipeline(int64_t runtimeN) {
        std::ostringstream out;
        out << "#include \"kernel_operator.h\"\n";
        if (wrapper) out << "#include \"" << tilingHeader << "\"\n";
        out << "using namespace AscendC;\n\n";
        out << "static __aicore__ inline uint32_t ceil_div_u32(uint32_t a, uint32_t b) { return (a + b - 1) / b; }\n";
        out << "static __aicore__ inline uint32_t min_u32(uint32_t a, uint32_t b) { return a < b ? a : b; }\n";
        out << "static __aicore__ inline uint32_t max_u32(uint32_t a, uint32_t b) { return a > b ? a : b; }\n\n";
        if (wrapper) {
            out << "static __aicore__ void generated_body(";
        } else {
            out << "extern \"C\" __global__ __aicore__ void " << kernel.getName().str() << "(";
        }
        bool first = true;
        for (unsigned i = 0; i < kernel.getNumArguments(); ++i) {
            Type type = kernel.getArgument(i).getType();
            if (auto memref = dyn_cast<MemRefType>(type)) {
                if (memorySpace(memref) == 1) {
                    if (!first) out << ", ";
                    out << "GM_ADDR arg" << i;
                    first = false;
                }
            } else if (isa<IndexType>(type)) {
                if (!first) out << ", ";
                out << "uint32_t " << (static_cast<int>(i) == nArg ? "n" : ("arg" + std::to_string(i)));
                first = false;
            }
        }
        out << ") {\n";

        llvm::DenseMap<Value, std::string> names;
        llvm::DenseMap<Value, int> ubIndex;
        for (unsigned i = 0; i < kernel.getNumArguments(); ++i) {
            Value arg = kernel.getArgument(i);
            Type type = arg.getType();
            if (auto memref = dyn_cast<MemRefType>(type)) {
                if (memorySpace(memref) == 1) names[arg] = "arg" + std::to_string(i);
                else if (memorySpace(memref) == 2) {
                    int index = static_cast<int>(ubIndex.size());
                    ubIndex[arg] = index;
                    names[arg] = "ub" + std::to_string(index);
                }
            } else if (isa<IndexType>(type)) {
                names[arg] = (static_cast<int>(i) == nArg ? "n" : ("arg" + std::to_string(i)));
            }
        }

        for (int argIndex : gmArgs) {
            std::string base = "arg" + std::to_string(argIndex);
            out << "    GlobalTensor<float> " << base << "Gm;\n";
            out << "    " << base << "Gm.SetGlobalBuffer((__gm__ float*)" << base << ", n);\n";
        }
        for (size_t i = 0; i < ubArgs.size(); ++i) {
            std::string kind = (i + 1 == ubArgs.size()) ? "VECOUT" : "VECIN";
            out << "    TQue<QuePosition::" << kind << ", 2> q" << i << ";\n";
        }
        if (!ubArgs.empty()) out << "    TPipe pipe;\n";
        for (size_t i = 0; i < ubArgs.size(); ++i) {
            out << "    pipe.InitBuffer(q" << i << ", 2, " << ubSizes[i] << " * sizeof(float));\n";
        }
        for (size_t i = 0; i < ubArgs.size(); ++i) out << "    LocalTensor<float> ub" << i << ";\n";

        printBlockPipeline(kernel.getBody().front(), 1, names, ubIndex, out);
        out << "}\n";
        appendWrapper(out);
        return out.str();
    }

    void printBlockPipeline(Block& block, int indent, llvm::DenseMap<Value, std::string> names,
                            const llvm::DenseMap<Value, int>& ubIndex, std::ostringstream& out,
                            bool inLoop = false) {
        auto line = [&](int level, const std::string& text) {
            out << std::string(level * 4, ' ') << text << "\n";
        };
        for (Operation& op : block) {
            if (auto forOp = dyn_cast<scf::ForOp>(op)) {
                std::string loopVar = "t" + std::to_string(loopCounter++);
                llvm::DenseMap<Value, std::string> bodyNames = names;
                bodyNames[forOp.getRegion().front().getArgument(0)] = loopVar;
                std::string lower = printValue(forOp.getLowerBound(), names);
                std::string step = printValue(forOp.getStep(), names);
                if (parallelize) {
                    lower = "GetBlockIdx() + " + lower;
                    step = "GetBlockNum() * " + step;
                }
                line(indent, "for (uint32_t " + loopVar + " = " + lower +
                     "; " + loopVar + " < " + printValue(forOp.getUpperBound(), names) +
                     "; " + loopVar + " += " + step + ") {");
                printBlockPipeline(forOp.getRegion().front(), indent + 1, bodyNames, ubIndex, out, true);
                line(indent, "}");
            } else if (auto ifOp = dyn_cast<scf::IfOp>(op)) {
                line(indent, "if (" + printValue(ifOp.getCondition(), names) + ") {");
                if (!ifOp.getThenRegion().empty()) printBlockPipeline(ifOp.getThenRegion().front(), indent + 1, names, ubIndex, out, inLoop);
                if (!ifOp.getElseRegion().empty()) {
                    line(indent, "} else {");
                    printBlockPipeline(ifOp.getElseRegion().front(), indent + 1, names, ubIndex, out, inLoop);
                }
                line(indent, "}");
            } else if (auto call = dyn_cast<func::CallOp>(op)) {
                printPipelineCall(call, indent, names, ubIndex, out, inLoop);
            }
        }
    }

    void printPipelineCall(func::CallOp call, int indent, const llvm::DenseMap<Value, std::string>& names,
                           const llvm::DenseMap<Value, int>& ubIndex, std::ostringstream& out, bool inLoop) {
        auto line = [&](const std::string& text) { out << std::string(indent * 4, ' ') << text << "\n"; };
        auto op = [&](unsigned index) { return printValue(call.getOperand(index), names); };
        auto ubOf = [&](unsigned operand) {
            auto found = ubIndex.find(call.getOperand(operand));
            return found == ubIndex.end() ? 0 : found->second;
        };
        StringRef callee = call.getCallee();
        if (callee.starts_with("ascend.copy_gm_to_ub")) {
            int index = ubOf(1);
            if (parallelize && !inLoop) {
                const std::string tileSize = std::to_string(tileElems);
                line("if (GetBlockIdx() < ceil_div_u32(n, " + tileSize + ")) {");
                line("    ub" + std::to_string(index) + " = q" + std::to_string(index) + ".AllocTensor<float>();");
                line("    DataCopy(ub" + std::to_string(index) + ", " + globalTensor(call.getOperand(0), names) +
                     "[GetBlockIdx() * " + tileSize + "], min_u32(n - GetBlockIdx() * " + tileSize + ", " + tileSize + "));");
                line("    q" + std::to_string(index) + ".EnQue(ub" + std::to_string(index) + ");");
                line("}");
            } else {
                line("ub" + std::to_string(index) + " = q" + std::to_string(index) + ".AllocTensor<float>();");
                line(std::string("DataCopy") +
                     "(ub" + std::to_string(index) + ", " + globalTensor(call.getOperand(0), names) +
                     "[" + op(2) + "], " + op(4) + ");");
                line("q" + std::to_string(index) + ".EnQue(ub" + std::to_string(index) + ");");
            }
        } else if (callee == "ascend.add_tiles") {
            int a = ubOf(0), b = ubOf(1), c = ubOf(2);
            line("ub" + std::to_string(a) + " = q" + std::to_string(a) + ".DeQue<float>();");
            line("ub" + std::to_string(b) + " = q" + std::to_string(b) + ".DeQue<float>();");
            line("ub" + std::to_string(c) + " = q" + std::to_string(c) + ".AllocTensor<float>();");
            line("Add(ub" + std::to_string(c) + ", ub" + std::to_string(a) + ", ub" + std::to_string(b) + ", " + op(3) + ");");
            line("q" + std::to_string(a) + ".FreeTensor(ub" + std::to_string(a) + ");");
            line("q" + std::to_string(b) + ".FreeTensor(ub" + std::to_string(b) + ");");
            line("q" + std::to_string(c) + ".EnQue(ub" + std::to_string(c) + ");");
        } else if (callee.starts_with("ascend.copy_ub_to_gm")) {
            int index = ubOf(1);
            line("ub" + std::to_string(index) + " = q" + std::to_string(index) + ".DeQue<float>();");
            line(std::string("DataCopy") +
                 "(" + globalTensor(call.getOperand(0), names) + "[" + op(3) + "], ub" +
                 std::to_string(index) + ", " + op(4) + ");");
            line("q" + std::to_string(index) + ".FreeTensor(ub" + std::to_string(index) + ");");
        } else if (callee == "ascend.sync") {
            line("PipeBarrier<PIPE_ALL>();");
        } else if (callee == "ascend.enqueue" || callee == "ascend.dequeue") {
            line("// queue operation is implicit in pipeline lowering");
        }
    }

private:
    func::FuncOp kernel;
    bool wrapper = false;
    bool parallelize = false;
    std::string operatorName = "vector_add";
    std::string tilingHeader = "vector_add_tiling.h";
    std::string tilingStruct = "VectorAddTilingData";
    int nArg = -1;
    int64_t tileElems = 4096;
    std::vector<int> gmArgs;
    std::vector<int> ubArgs;
    std::vector<int64_t> ubSizes;
    int loopCounter = 0;

    static int memorySpace(MemRefType type) {
        if (auto attr = dyn_cast<IntegerAttr>(type.getMemorySpace())) return attr.getInt();
        return 0;
    }

    static std::string quote(StringRef value) {
        return value.str();
    }

    std::string valueName(Value value, const llvm::DenseMap<Value, std::string>& names) const {
        auto found = names.find(value);
        if (found != names.end()) return found->second;
        return "/* value */";
    }

    std::string printValue(Value value, const llvm::DenseMap<Value, std::string>& names) const {
        auto found = names.find(value);
        if (found != names.end()) return found->second;
        Operation* op = value.getDefiningOp();
        if (!op) return "0";
        if (auto constant = dyn_cast<arith::ConstantIndexOp>(op)) return std::to_string(constant.value());
        if (auto constant = dyn_cast<arith::ConstantIntOp>(op)) return std::to_string(constant.value());
        auto operand = [&](unsigned index) { return printValue(op->getOperand(index), names); };
        StringRef name = op->getName().getStringRef();
        if (name == "arith.addi") {
            if (parallelize && operand(1) == "1") return "(" + operand(0) + " + GetBlockNum())";
            return "(" + operand(0) + " + " + operand(1) + ")";
        }
        if (name == "arith.subi") return "(" + operand(0) + " - " + operand(1) + ")";
        if (name == "arith.muli") return "(" + operand(0) + " * " + operand(1) + ")";
        if (name == "arith.divui") return "(" + operand(0) + " / " + operand(1) + ")";
        if (name == "arith.ceildivui") return "ceil_div_u32(" + operand(0) + ", " + operand(1) + ")";
        if (name == "arith.minui" || name == "arith.minsi") return "min_u32(" + operand(0) + ", " + operand(1) + ")";
        if (name == "arith.maxui" || name == "arith.maxsi") return "max_u32(" + operand(0) + ", " + operand(1) + ")";
        if (name == "arith.index_cast") return operand(0);
        if (auto cmp = dyn_cast<arith::CmpIOp>(op)) {
            StringRef pred;
            switch (cmp.getPredicate()) {
                case arith::CmpIPredicate::eq: pred = "=="; break;
                case arith::CmpIPredicate::ne: pred = "!="; break;
                case arith::CmpIPredicate::slt:
                case arith::CmpIPredicate::ult: pred = "<"; break;
                case arith::CmpIPredicate::sle:
                case arith::CmpIPredicate::ule: pred = "<="; break;
                case arith::CmpIPredicate::sgt:
                case arith::CmpIPredicate::ugt: pred = ">"; break;
                case arith::CmpIPredicate::sge:
                case arith::CmpIPredicate::uge: pred = ">="; break;
            }
            return "(" + printValue(cmp.getLhs(), names) + " " + pred.str() + " " + printValue(cmp.getRhs(), names) + ")";
        }
        return "0";
    }

    std::string globalTensor(Value value, const llvm::DenseMap<Value, std::string>& names) const {
        auto found = names.find(value);
        if (found == names.end()) return "/* gm */";
        return found->second + "Gm";
    }

    std::string buffer(Value value, const llvm::DenseMap<Value, std::string>& names) const {
        auto found = names.find(value);
        if (found == names.end()) return "ub";
        return found->second;
    }

    void appendWrapper(std::ostringstream& out) {
        if (!wrapper) return;
        out << "\n";
        out << "extern \"C\" __global__ __aicore__ void " << operatorName
            << "(GM_ADDR arg0, GM_ADDR arg1, GM_ADDR arg2, GM_ADDR workspace, GM_ADDR tiling) {\n";
        out << "    (void)workspace;\n";
        out << "    REGISTER_TILING_DEFAULT(" << tilingStruct << ");\n";
        out << "    GET_TILING_DATA(tilingData, tiling);\n";
        out << "    generated_body(arg0, arg1, arg2, tilingData.size);\n";
        out << "}\n";
    }

    void printBlock(Block& block, int indent, llvm::DenseMap<Value, std::string> names, std::ostringstream& out) {
        auto line = [&](int level, const std::string& text) {
            out << std::string(level * 4, ' ') << text << "\n";
        };
        for (Operation& op : block) {
            if (auto forOp = dyn_cast<scf::ForOp>(op)) {
                std::string loopVar = "t" + std::to_string(loopCounter++);
                llvm::DenseMap<Value, std::string> bodyNames = names;
                bodyNames[forOp.getRegion().front().getArgument(0)] = loopVar;
                std::string lower = printValue(forOp.getLowerBound(), names);
                std::string step = printValue(forOp.getStep(), names);
                if (parallelize) {
                    lower = "GetBlockIdx() + " + lower;
                    step = "GetBlockNum() * " + step;
                }
                line(indent, "for (uint32_t " + loopVar + " = " + lower +
                     "; " + loopVar + " < " + printValue(forOp.getUpperBound(), names) +
                     "; " + loopVar + " += " + step + ") {");
                printBlock(forOp.getRegion().front(), indent + 1, bodyNames, out);
                line(indent, "}");
            } else if (auto ifOp = dyn_cast<scf::IfOp>(op)) {
                line(indent, "if (" + printValue(ifOp.getCondition(), names) + ") {");
                if (!ifOp.getThenRegion().empty()) printBlock(ifOp.getThenRegion().front(), indent + 1, names, out);
                if (!ifOp.getElseRegion().empty()) {
                    line(indent, "} else {");
                    printBlock(ifOp.getElseRegion().front(), indent + 1, names, out);
                }
                line(indent, "}");
            } else if (auto call = dyn_cast<func::CallOp>(op)) {
                printCall(call, indent, names, out);
            }
        }
    }

    void printCall(func::CallOp call, int indent, const llvm::DenseMap<Value, std::string>& names,
                   std::ostringstream& out) {
        auto line = [&](const std::string& text) {
            out << std::string(indent * 4, ' ') << text << "\n";
        };
        StringRef callee = call.getCallee();
        auto op = [&](unsigned index) { return printValue(call.getOperand(index), names); };
        if (callee.starts_with("ascend.copy_gm_to_ub")) {
            line(std::string("DataCopy") +
                 "(" + buffer(call.getOperand(1), names) + "[" + op(3) + "], " +
                 globalTensor(call.getOperand(0), names) + "[" + op(2) + "], " + op(4) + ");");
            line("PipeBarrier<PIPE_ALL>();");
        } else if (callee.starts_with("ascend.copy_ub_to_gm")) {
            line(std::string("DataCopy") +
                 "(" + globalTensor(call.getOperand(0), names) + "[" + op(3) + "], " +
                 buffer(call.getOperand(1), names) + "[" + op(2) + "], " + op(4) + ");");
            line("PipeBarrier<PIPE_ALL>();");
        } else if (callee == "ascend.add") {
            line("Add(" + buffer(call.getOperand(0), names) + "[" + op(3) + "], " +
                 buffer(call.getOperand(0), names) + "[" + op(1) + "], " +
                 buffer(call.getOperand(0), names) + "[" + op(2) + "], " + op(4) + ");");
            line("PipeBarrier<PIPE_ALL>();");
        } else if (callee == "ascend.muls") {
            std::string scalar = call.getNumOperands() > 4 ? op(4) : "1.0f";
            line("Muls(" + buffer(call.getOperand(0), names) + "[" + op(2) + "], " +
                 buffer(call.getOperand(0), names) + "[" + op(1) + "], " + scalar + ", " + op(3) + ");");
            line("PipeBarrier<PIPE_ALL>();");
        } else if (callee == "ascend.sync") {
            line("PipeBarrier<PIPE_ALL>();");
        } else if (callee == "ascend.enqueue") {
            line("// enqueue: 队列操作将在流水降级阶段展开");
        } else if (callee == "ascend.dequeue") {
            line("// dequeue: 队列操作将在流水降级阶段展开");
        }
    }
};


std::string formatDouble(double value) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(3) << value;
    return stream.str();
}

std::string jsonEscape(StringRef value) {
    std::string out;
    for (char ch : value) {
        switch (ch) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\t': out += "\\t"; break;
        default: out += ch;
        }
    }
    return out;
}

struct SwimEvent {
    std::string id;
    std::string lane;
    std::string label;
    double startNs = 0.0;
    double endNs = 0.0;
    int64_t tile = -1;
    std::vector<std::string> deps;
};

std::string swimLane(StringRef callee) {
    if (callee.starts_with("ascend.copy_gm_to_ub")) return "MTE2";
    if (callee.starts_with("ascend.copy_ub_to_gm")) return "MTE3";
    if (callee.starts_with("ascend.add") || callee.starts_with("ascend.mul")) return "Vector";
    if (callee == "ascend.sync") return "Scalar";
    return "Scalar";
}

std::string swimLabel(StringRef callee, int64_t tile, char suffix) {
    std::string name;
    if (callee.starts_with("ascend.copy_gm_to_ub")) name = "MTE2 load";
    else if (callee.starts_with("ascend.copy_ub_to_gm")) name = "MTE3 store";
    else if (callee == "ascend.add" || callee == "ascend.add_tiles") name = "Vector add";
    else if (callee == "ascend.sync") name = "Sync";
    else name = callee.str();
    if (tile >= 0) name += " tile " + std::to_string(tile);
    if (suffix) {
        name += " ";
        name += suffix;
    }
    return name;
}

std::string renderSwimlaneJson(func::FuncOp kernel, int64_t nValue, int64_t tileElems,
                               const HardwareConfig& hw) {
    const int64_t tileCount = nValue > 0 ? (nValue + tileElems - 1) / tileElems : 1;
    const int64_t visibleTiles = std::min<int64_t>(tileCount, 6);
    const std::string mode = kernel->hasAttr("ascendc.mode") &&
            kernel->getAttrOfType<StringAttr>("ascendc.mode").getValue() == "pipeline"
        ? "pipeline" : "serial";
    const double tileBytes = static_cast<double>(tileElems) * 4.0;
    const double mte2Dur = tileBytes / hw.mte2BandwidthGBps;
    const double mte3Dur = tileBytes / hw.mte3BandwidthGBps;
    const double vecDur = tileBytes / hw.vectorBandwidthGBps;
    const double syncDur = 20.0;

    std::vector<SwimEvent> events;
    double mte2End = 0.0, mte3End = 0.0, vecEnd = 0.0, scalarEnd = 0.0;
    auto emit = [&](const std::string& id, const std::string& lane, const std::string& label,
                    double dur, int64_t tile, const std::vector<std::string>& deps) {
        SwimEvent e;
        e.id = id;
        e.lane = lane;
        e.label = label;
        e.tile = tile;
        e.deps = deps;
        events.push_back(e);
        double laneEnd = 0.0;
        if (lane == "MTE2") laneEnd = mte2End;
        else if (lane == "MTE3") laneEnd = mte3End;
        else if (lane == "Vector") laneEnd = vecEnd;
        else laneEnd = scalarEnd;
        for (const auto& depId : deps) {
            for (const auto& d : events) {
                if (d.id == depId) { laneEnd = std::max(laneEnd, d.endNs); break; }
            }
        }
        e.startNs = laneEnd;
        e.endNs = laneEnd + dur;
        if (lane == "MTE2") mte2End = e.endNs;
        else if (lane == "MTE3") mte3End = e.endNs;
        else if (lane == "Vector") vecEnd = e.endNs;
        else scalarEnd = e.endNs;
        events.back() = e;
    };

    if (mode == "pipeline") {
        emit("loadA_0", "MTE2", swimLabel("ascend.copy_gm_to_ub", 0, 'A'), mte2Dur, 0, {});
        emit("loadB_0", "MTE2", swimLabel("ascend.copy_gm_to_ub", 0, 'B'), mte2Dur, 0, {});
        for (int64_t t = 0; t < visibleTiles; ++t) {
            const int64_t next = t + 1;
            if (next < tileCount && next < visibleTiles) {
                emit("loadA_" + std::to_string(next), "MTE2",
                     swimLabel("ascend.copy_gm_to_ub", next, 'A'), mte2Dur, next,
                     {"loadA_" + std::to_string(t)});
                emit("loadB_" + std::to_string(next), "MTE2",
                     swimLabel("ascend.copy_gm_to_ub", next, 'B'), mte2Dur, next,
                     {"loadB_" + std::to_string(t)});
            }
            std::vector<std::string> addDeps = {"loadA_" + std::to_string(t), "loadB_" + std::to_string(t)};
            if (t > 0) addDeps.push_back("store_" + std::to_string(t - 1));
            emit("add_" + std::to_string(t), "Vector", swimLabel("ascend.add_tiles", t, 0), vecDur, t, addDeps);
            emit("store_" + std::to_string(t), "MTE3", swimLabel("ascend.copy_ub_to_gm", t, 0), mte3Dur, t,
                 {"add_" + std::to_string(t)});
        }
        emit("sync", "Scalar", "SyncAll", syncDur, -1, {"store_" + std::to_string(visibleTiles - 1)});
    } else {
        for (int64_t t = 0; t < visibleTiles; ++t) {
            std::vector<std::string> loadADeps;
            if (t > 0) loadADeps.push_back("store_" + std::to_string(t - 1));
            emit("loadA_" + std::to_string(t), "MTE2", swimLabel("ascend.copy_gm_to_ub", t, 'A'), mte2Dur, t, loadADeps);
            emit("loadB_" + std::to_string(t), "MTE2", swimLabel("ascend.copy_gm_to_ub", t, 'B'), mte2Dur, t,
                 {"loadA_" + std::to_string(t)});
            emit("add_" + std::to_string(t), "Vector", swimLabel("ascend.add", t, 0), vecDur, t,
                 {"loadB_" + std::to_string(t)});
            emit("store_" + std::to_string(t), "MTE3", swimLabel("ascend.copy_ub_to_gm", t, 0), mte3Dur, t,
                 {"add_" + std::to_string(t)});
        }
        emit("sync", "Scalar", "SyncAll", syncDur, -1, {"store_" + std::to_string(visibleTiles - 1)});
    }

    std::ostringstream out;
    out << "{\n";
    out << "  \"function\": \"" << jsonEscape(kernel.getName()) << "\",\n";
    out << "  \"mode\": \"" << mode << "\",\n";
    out << "  \"n\": " << nValue << ",\n";
    out << "  \"tile_elems\": " << tileElems << ",\n";
    out << "  \"tile_count\": " << tileCount << ",\n";
    out << "  \"visible_tiles\": " << visibleTiles << ",\n";
    out << "  \"lanes\": [\"MTE2\", \"Vector\", \"MTE3\", \"Scalar\"],\n";
    out << "  \"events\": [\n";
    for (size_t i = 0; i < events.size(); ++i) {
        const auto& e = events[i];
        out << "    {\n";
        out << "      \"id\": \"" << jsonEscape(e.id) << "\",\n";
        out << "      \"lane\": \"" << jsonEscape(e.lane) << "\",\n";
        out << "      \"label\": \"" << jsonEscape(e.label) << "\",\n";
        out << "      \"tile\": " << e.tile << ",\n";
        out << "      \"start_us\": " << formatDouble(e.startNs / 1000.0) << ",\n";
        out << "      \"end_us\": " << formatDouble(e.endNs / 1000.0) << ",\n";
        out << "      \"duration_us\": " << formatDouble((e.endNs - e.startNs) / 1000.0) << ",\n";
        out << "      \"deps\": [";
        for (size_t j = 0; j < e.deps.size(); ++j) {
            if (j) out << ", ";
            out << "\"" << jsonEscape(e.deps[j]) << "\"";
        }
        out << "]\n";
        out << "    }" << (i + 1 == events.size() ? "" : ",") << "\n";
    }
    out << "  ]\n";
    out << "}\n";
    return out.str();
}

std::string renderCostJson(func::FuncOp kernel, int64_t nValue, int64_t tileElems,
                           const Cost& cost, const std::string& mode, int blocks,
                           const HardwareConfig& hw, const std::vector<std::string>& warnings) {
    const int parallelBlocks = std::max(1, blocks);
    const double serialNs = hw.launchOverheadNs + cost.ns / parallelBlocks;
    const double pipelineNs = hw.launchOverheadNs +
        (std::max({cost.mte2Ns, cost.mte3Ns, cost.vecNs}) + cost.loopNs + cost.branchNs) / parallelBlocks;
    const double estimatedNs = mode == "pipeline" ? pipelineNs : serialNs;
    std::ostringstream out;
    out << "{\n";
    out << "  \"function\": \"" << kernel.getName().str() << "\",\n";
    out << "  \"mode\": \"" << mode << "\",\n";
    out << "  \"runtime_n\": " << nValue << ",\n";
    out << "  \"tile_elems\": " << tileElems << ",\n";
    out << "  \"blocks\": " << parallelBlocks << ",\n";
    out << "  \"launch_overhead_ns\": " << formatDouble(hw.launchOverheadNs) << ",\n";
    out << "  \"serial_estimate_ns\": " << formatDouble(serialNs) << ",\n";
    out << "  \"estimated_ns\": " << formatDouble(estimatedNs) << ",\n";
    out << "  \"estimated_us\": " << formatDouble(estimatedNs / 1000.0) << ",\n";
    out << "  \"bytes\": " << formatDouble(cost.bytes) << ",\n";
    out << "  \"elements\": " << formatDouble(cost.elements) << ",\n";
    out << "  \"resources_ns\": {\n";
    out << "    \"MTE2\": " << formatDouble(cost.mte2Ns) << ",\n";
    out << "    \"MTE3\": " << formatDouble(cost.mte3Ns) << ",\n";
    out << "    \"VECTOR\": " << formatDouble(cost.vecNs) << ",\n";
    out << "    \"SYNC\": " << formatDouble(cost.syncNs) << ",\n";
    out << "    \"BRANCH\": " << formatDouble(cost.branchNs) << ",\n";
    out << "    \"LOOP\": " << formatDouble(cost.loopNs) << "\n";
    out << "  },\n";
    out << "  \"model\": \"" << (mode == "pipeline" ? "pipeline-overlap-roofline-v0" : "serial-roofline-v0") << "\",\n";
    out << "  \"warnings\": [";
    for (size_t i = 0; i < warnings.size(); ++i) {
        if (i) out << ", ";
        out << "\"" << warnings[i] << "\"";
    }
    out << "]\n";
    out << "}\n";
    return out.str();
}

} // namespace

static cl::opt<std::string> inputFile(cl::Positional, cl::desc("<input.mlir>"), cl::Required);
static cl::opt<int64_t> runtimeN("n", cl::desc("Runtime vector length"), cl::init(131072));
static cl::opt<std::string> costFile("cost", cl::desc("Write cost JSON to file"), cl::init(""));
static cl::opt<std::string> codeFile("code", cl::desc("Write generated AscendC source to file"), cl::init(""));
static cl::opt<bool> swimlane("swimlane", cl::desc("Emit swimlane analysis JSON to stdout"), cl::init(false));
static cl::opt<bool> operatorWrapper("operator-wrapper", cl::desc("Wrap the generated body in an AscendC operator kernel"),
                                     cl::init(false));
static cl::opt<std::string> operatorName("operator-name", cl::desc("AscendC operator kernel name"), cl::init("vector_add"));
static cl::opt<std::string> tilingHeader("tiling-header", cl::desc("Tiling header included by the operator wrapper"),
                                         cl::init("vector_add_tiling.h"));
static cl::opt<std::string> tilingStruct("tiling-struct", cl::desc("Tiling struct used by the operator wrapper"),
                                         cl::init("VectorAddTilingData"));

int main(int argc, char** argv) {
    InitLLVM init(argc, argv);
    cl::ParseCommandLineOptions(argc, argv, "AscendC MLIR mapping/schedule analyzer\n");

    DialectRegistry registry;
    registry.insert<func::FuncDialect, scf::SCFDialect, arith::ArithDialect, memref::MemRefDialect>();
    MLIRContext context(registry);
    context.loadAllAvailableDialects();

    auto module = parseSourceFile<ModuleOp>(inputFile, &context);
    if (!module) {
        llvm::errs() << "failed to parse MLIR input\n";
        return 1;
    }
    if (failed(verify(*module))) {
        llvm::errs() << "MLIR verification failed\n";
        return 1;
    }

    func::FuncOp kernel;
    module->walk([&](func::FuncOp func) {
        if (func.isDeclaration()) return WalkResult::advance();
        if (func->hasAttr("ascendc.kernel")) {
            kernel = func;
            return WalkResult::interrupt();
        }
        return WalkResult::advance();
    });
    if (!kernel) {
        llvm::errs() << "no func.func with ascendc.kernel attribute\n";
        return 1;
    }

    HardwareConfig hw;
    CostAnalyzer analyzer(kernel, runtimeN, hw);
    Cost cost = analyzer.run();

    if (swimlane) {
        std::string swimJson = renderSwimlaneJson(kernel, runtimeN, analyzer.getTileElems(), analyzer.getHardware());
        llvm::outs() << swimJson;
        return 0;
    }

    std::string json = renderCostJson(kernel, runtimeN, analyzer.getTileElems(), cost,
                                      analyzer.getMode(), analyzer.getBlocks(), analyzer.getHardware(),
                                      analyzer.getWarnings());

    if (costFile.empty()) {
        llvm::outs() << json;
    } else {
        std::error_code ec;
        raw_fd_ostream out(costFile, ec);
        if (ec) {
            llvm::errs() << "cannot write cost file: " << ec.message() << "\n";
            return 1;
        }
        out << json;
    }

    if (!codeFile.empty()) {
        CodeGenerator generator(kernel, operatorWrapper, operatorName, tilingHeader, tilingStruct);
        std::string code = generator.generate(runtimeN);
        std::error_code ec;
        raw_fd_ostream out(codeFile, ec);
        if (ec) {
            llvm::errs() << "cannot write code file: " << ec.message() << "\n";
            return 1;
        }
        out << code;
    }
    return 0;
}