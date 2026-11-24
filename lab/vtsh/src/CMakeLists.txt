add_executable(
    vtsh
    main.c
    vtsh.c
    commands/command.c
    commands/builtin_cd.c
    commands/builtin_exit.c
    parser.c
    executor.c
)

set_target_properties(vtsh PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS NO
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

target_include_directories(
    vtsh
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_compile_definitions(vtsh PRIVATE _POSIX_C_SOURCE=200809L)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(vtsh PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wstrict-prototypes
    )
endif()
