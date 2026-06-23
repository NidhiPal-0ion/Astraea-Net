cmake_minimum_required(VERSION 3.20)
project(HftXdpBypass CXX C)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Enforce strict compiler warnings for low-latency paths
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -O3 -march=native -flto")

find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBBPF REQUIRED libbpf)
pkg_check_modules(LIBXDP REQUIRED libxdp)
pkg_check_modules(LIBURING REQUIRED liburing)

# Create output directories for neatness
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

find_program(CLANG_EXE clang REQUIRED)

set(BPF_TARGET xdp_prog.o)
set(BPF_SOURCE ${CMAKE_SOURCE_DIR}/src/xdp_prog.c)

# Custom command to compile eBPF source into object code
add_custom_command(
    OUTPUT ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${BPF_TARGET}
    COMMAND ${CLANG_EXE} -O2 -g -target bpf -c ${BPF_SOURCE} -o ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${BPF_TARGET}
    DEPENDS ${BPF_SOURCE}
    COMMENT "Compiling eBPF Kernel Program..."
)
add_custom_target(ebpf_prog ALL DEPENDS ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${BPF_TARGET})

include_directories(include)
include_directories(SYSTEM ${LIBBPF_INCLUDE_DIRS} ${LIBXDP_INCLUDE_DIRS} ${LIBURING_INCLUDE_DIRS})

add_library(hft_xdp_engine STATIC
    src/umem_manager.cpp
    src/XdpBypassEngine.cpp
    src/io_uring_loop.cpp
)

target_link_libraries(hft_xdp_engine PUBLIC ${LIBBPF_LIBRARIES} ${LIBXDP_LIBRARIES} ${LIBURING_LIBRARIES} pthread)
add_dependencies(hft_xdp_engine ebpf_prog)

# Benchmarking Suite
find_package(benchmark QUIET)
if (benchmark_FOUND)
    add_executable(pipeline_benchmark src/pipeline_benchmark.cpp)
    target_link_libraries(pipeline_benchmark PRIVATE benchmark::benchmark benchmark::benchmark_main hft_xdp_engine)
    set_target_properties(pipeline_benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
else()
    message(WARNING "Google Benchmark not found. Skipping pipeline_benchmark target.")
endif()
