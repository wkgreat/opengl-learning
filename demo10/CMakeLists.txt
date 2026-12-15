set(DEMO demo10)
set(DEMO9_DIR ${CMAKE_SOURCE_DIR}/demo9)

# 复用 demo9 的场景代码（shader 封装 + mesh）
add_executable(${DEMO} demo10.cpp
    ${DEMO9_DIR}/shader.cpp
    ${DEMO9_DIR}/normal_shader.cpp)
target_include_directories(${DEMO} PRIVATE ${DEMO9_DIR})

add_custom_command(TARGET ${DEMO} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
        "${DEMO9_DIR}/shader.vs"
        "$<TARGET_FILE_DIR:${DEMO}>/"
    COMMAND ${CMAKE_COMMAND} -E copy
        "${DEMO9_DIR}/shader.fs"
        "$<TARGET_FILE_DIR:${DEMO}>/"
    COMMAND ${CMAKE_COMMAND} -E copy
        "${DEMO9_DIR}/normal_shader.vs"
        "$<TARGET_FILE_DIR:${DEMO}>/"
    COMMAND ${CMAKE_COMMAND} -E copy
        "${DEMO9_DIR}/normal_shader.gs"
        "$<TARGET_FILE_DIR:${DEMO}>/"
    COMMAND ${CMAKE_COMMAND} -E copy
        "${DEMO9_DIR}/normal_shader.fs"
        "$<TARGET_FILE_DIR:${DEMO}>/"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:${DEMO}>/assets"
    COMMENT "Copying demo9 resources to demo10"
)

target_link_libraries(${DEMO} PRIVATE glfw)
target_link_libraries(${DEMO} PRIVATE glad::glad)
target_include_directories(${DEMO} PRIVATE ${Stb_INCLUDE_DIR})
target_link_libraries(${DEMO} PRIVATE glm::glm-header-only)

# 源码（含复用 demo9 的部分）使用 UTF-8 编码，避免 MSVC 按本地代码页读取时
# 把中文注释行尾的换行一并吃掉，导致下一行代码被并入注释
if(MSVC)
    target_compile_options(${DEMO} PRIVATE /utf-8)
endif()

# ---------------------------------------------------------------------------
# NVIDIA Nsight Perf SDK（nvperf）
#   未指定 NVPERF_SDK_ROOT 或路径无效时，demo10 退化为普通 demo9 场景
# ---------------------------------------------------------------------------
set(NVPERF_SDK_ROOT "D:/windows/softwares/NVIDIA_Nsight_Perf_SDK_2026.3_Public_Windows" CACHE PATH "NVIDIA Nsight Perf SDK root directory")
set(NVPERF_UTILITY_INCLUDE_DIR "${NVPERF_SDK_ROOT}/redist/NvPerfUtility/include")
set(NVPERF_INCLUDE_DIR "${NVPERF_SDK_ROOT}/NvPerf/include")
set(NVPERF_OS_INCLUDE_DIR "${NVPERF_INCLUDE_DIR}/windows-desktop-x64")
set(NVPERF_RUNTIME_DLL "${NVPERF_SDK_ROOT}/NvPerf/bin/x64/nvperf_grfx_host.dll")

if(EXISTS "${NVPERF_UTILITY_INCLUDE_DIR}/NvPerfReportGeneratorOpenGL.h"
   AND EXISTS "${NVPERF_OS_INCLUDE_DIR}/nvperf_host_impl.h"
   AND EXISTS "${NVPERF_RUNTIME_DLL}")
    message(STATUS "demo10: found Nsight Perf SDK at ${NVPERF_SDK_ROOT}")
    target_compile_definitions(${DEMO} PRIVATE DEMO10_ENABLE_NVPERF=1)
    target_include_directories(${DEMO} PRIVATE
        "${NVPERF_UTILITY_INCLUDE_DIR}"
        "${NVPERF_INCLUDE_DIR}"
        "${NVPERF_OS_INCLUDE_DIR}")
    # nvperf_host_impl.h 运行时动态加载 nvperf_grfx_host.dll
    add_custom_command(TARGET ${DEMO} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${NVPERF_RUNTIME_DLL}"
            "$<TARGET_FILE_DIR:${DEMO}>/"
        COMMENT "Copying nvperf_grfx_host.dll")
else()
    message(STATUS "demo10: Nsight Perf SDK not found, nvperf instrumentation disabled")
endif()
