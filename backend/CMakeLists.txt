cmake_minimum_required(VERSION 3.21)
project(AscendCHardwareStudioServer VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Network)

add_executable(ascendc-hardware-studio-server
    src/main.cpp
    src/DesignModel.cpp
    src/HardwareCodeGenerator.cpp
    src/StudioServer.cpp
)

target_link_libraries(ascendc-hardware-studio-server PRIVATE Qt6::Core Qt6::Network)
target_compile_options(ascendc-hardware-studio-server PRIVATE -Wall -Wextra -Wno-unused-parameter)