cmake_minimum_required(VERSION 3.20)
project(AscendCMLIR LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(MLIR REQUIRED CONFIG PATHS "/usr/lib/llvm-21/lib/cmake/mlir" NO_DEFAULT_PATH)
list(APPEND CMAKE_MODULE_PATH "${MLIR_CMAKE_DIR}")
include(AddLLVM)
include(AddMLIR)

include_directories(${MLIR_INCLUDE_DIRS})

add_executable(ascendc-mlir-opt
    tools/ascendc-mlir-opt.cpp
)

target_link_libraries(ascendc-mlir-opt PRIVATE
    MLIRIR
    MLIRParser
    MLIRSupport
    MLIRFuncDialect
    MLIRSCFDialect
    MLIRArithDialect
    MLIRMemRefDialect
    LLVMSupport
    LLVMCore
)