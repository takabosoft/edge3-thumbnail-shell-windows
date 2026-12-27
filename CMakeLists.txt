cmake_minimum_required(VERSION 3.20)

project(edge3-thumbnail-shell-windows VERSION 0.9.5 LANGUAGES CXX)

# C++設定
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# clang-cl前提（明示は不要だがログ確認用）
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER}")

# 外部ライブラリ
add_subdirectory(external/edge3-thumbnail-cpp)

# DLL作成
add_library(edge3-thumbnail-shell-windows SHARED
    src/DllMain.cpp
    src/third_party/std_image_resize2.cpp
    src/edge3_thumbnail.def
)

if (WIN32)
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/src/version.rc.in
        ${CMAKE_CURRENT_BINARY_DIR}/version.rc
        @ONLY
    )

    target_sources(edge3-thumbnail-shell-windows PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}/version.rc
    )
endif()

# includeパス
target_include_directories(edge3-thumbnail-shell-windows PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/external/stb
)

# 外部ライブラリの公開ヘッダを使えるようにする
target_link_libraries(edge3-thumbnail-shell-windows PRIVATE
    edge3-thumbnail-cpp
)

# Win32 / COM 用リンク
target_link_libraries(edge3-thumbnail-shell-windows PRIVATE
    ole32
    oleaut32
    uuid
)

# Windows DLLとしての定義
target_compile_definitions(edge3-thumbnail-shell-windows PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

# CRT設定（重要）
set_target_properties(edge3-thumbnail-shell-windows PROPERTIES
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
)

# 出力名
set_target_properties(edge3-thumbnail-shell-windows PROPERTIES
    OUTPUT_NAME "Edge3Thumbnail"
)

# 警告設定
if (MSVC)
    target_compile_options(edge3-thumbnail-shell-windows PRIVATE
        /W4
        /permissive-
    )
else()
    target_compile_options(edge3-thumbnail-shell-windows PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

include(CTest)

if (BUILD_TESTING)
    add_executable(edge3-thumbnail-shell-tests
        tests/ThumbnailResizerTest.cpp
        src/third_party/std_image_resize2.cpp
    )

    target_include_directories(edge3-thumbnail-shell-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/external/stb
    )

    target_link_libraries(edge3-thumbnail-shell-tests PRIVATE
        edge3-thumbnail-cpp
    )

    add_custom_command(
        TARGET edge3-thumbnail-shell-tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${CMAKE_CURRENT_SOURCE_DIR}/external/edge3-thumbnail-cpp/tests/data/sample_ratio.edg3
                $<TARGET_FILE_DIR:edge3-thumbnail-shell-tests>/sample_ratio.edg3
        COMMENT "Copying thumbnail test data next to edge3-thumbnail-shell-tests.exe"
    )

    add_test(NAME edge3-thumbnail-shell-tests COMMAND edge3-thumbnail-shell-tests)
endif()
