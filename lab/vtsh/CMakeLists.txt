cmake_minimum_required(VERSION 3.16)
project(vtsh LANGUAGES C)

add_executable(vtsh
    src/main.c
    src/commands/command.c
    src/parser.c
    src/executor.c
    src/commands/builtin_cd.c
    src/commands/builtin_exit.c
)
target_compile_features(vtsh PRIVATE c_std_11)
target_compile_definitions(vtsh PRIVATE _POSIX_C_SOURCE=200809L)
target_compile_options(vtsh PRIVATE -Wall -Wextra -Werror)
target_include_directories(vtsh PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
set_target_properties(vtsh PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
