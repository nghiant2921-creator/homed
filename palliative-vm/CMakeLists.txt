cmake_minimum_required(VERSION 3.16)
project(palliative_vm_c LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(palliative_vm_core STATIC
    src/core/value.c
    src/core/stack.c
    src/core/vm.c
)
target_include_directories(palliative_vm_core PUBLIC src/core)

add_executable(palliative_vm_smoke src/core/main.c)
target_link_libraries(palliative_vm_smoke PRIVATE palliative_vm_core)

enable_testing()
add_executable(test_vm tests/test_vm.c)
target_link_libraries(test_vm PRIVATE palliative_vm_core)
add_test(NAME core_vm_tests COMMAND test_vm)