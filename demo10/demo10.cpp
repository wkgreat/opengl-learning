/*
    使用 demo9 的场景（带法线绘制的旋转立方体）演示 NVIDIA Nsight Perf SDK

    - 按空格键：开始对下一帧采集 GPU 性能计数器（PushRange/PopRange 会为每个
      区间单独生成数据），采集结束后在 HtmlReports/demo10 下生成 HTML 报告
    - 报告内容包含各区间（Frame / DrawCube / DrawNormals）的 GPU 指标，
      可用浏览器直接打开 index.html 查看

    编译时若未找到 Nsight Perf SDK（-DNVPERF_SDK_ROOT=...），会退化为普通 demo9 场景。
*/
#define STB_IMAGE_IMPLEMENTATION
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <iostream>
#include <string>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include "shader.h"
#include "normal_shader.h"
#include "mesh.h"

#if defined(DEMO10_ENABLE_NVPERF)
#ifdef _WIN32
// 与 Nsight Perf SDK 自带的 OpenGL sample 保持一致：
// 避免 glad / Windows 头文件与 nvperf 头文件之间的宏重定义
#undef APIENTRY
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif
#include <nvperf_host_impl.h>
#include <NvPerfReportGeneratorOpenGL.h>
#endif

int WIDTH = 800;
int HEIGHT = 600;

GLFWwindow *glInitWindow()
{

    glfwSetErrorCallback([](int code, const char *desc)
                         { std::cerr << "GLFW Error " << code << ": " << desc << std::endl; });

    // glfw初始化
    if (!glfwInit())
    {
        std::cerr << "Failed to init GLFW" << std::endl;
        return nullptr;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // glfw窗口
    GLFWwindow *window = glfwCreateWindow(WIDTH, HEIGHT, "opengl-learning demo10", NULL, NULL);
    if (window == NULL)
    {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return nullptr;
    }
    glfwMakeContextCurrent(window);

    // 加载glad
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return nullptr;
    }

    // 设置viewport
    glViewport(0, 0, WIDTH, HEIGHT);
    // 窗口resize回调
    glfwSetFramebufferSizeCallback(window,
                                   [](GLFWwindow *window, int width, int height)
                                   { 
                                    WIDTH = width; 
                                    HEIGHT = height; 
                                    glViewport(0, 0, width, height); });

    return window;
}

#if defined(DEMO10_ENABLE_NVPERF)
static nv::perf::profiler::ReportGeneratorOpenGL g_nvperf;
static nv::perf::ClockInfo g_clockInfo;
static bool g_nvperfReady = false;
static bool g_reportWritten = false;

static void nvperfInit(GLFWwindow *window)
{
    if (!g_nvperf.InitializeReportGenerator())
    {
        std::cerr << "NvPerf: InitializeReportGenerator failed, profiling disabled." << std::endl;
        glfwSetWindowTitle(window, "opengl-learning demo10 - Nsight Perf: initialization failed");
        return;
    }

    // 锁定 GPU 到额定 TDP，保证不同次采集的结果可比；退出时恢复
    // （必须在 InitializeNvPerf 之后调用）
    g_clockInfo = nv::perf::OpenGLGetDeviceClockState();
    nv::perf::OpenGLSetDeviceClockState(NVPW_DEVICE_CLOCK_SETTING_LOCK_TO_RATED_TDP);

    g_nvperf.SetFrameLevelRangeName("Frame"); // 每帧自动加上父区间
    g_nvperf.SetNumNestingLevels(2);          // Frame -> DrawCube / DrawNormals
    g_nvperf.SetMaxNumRanges(3);              // Frame + DrawCube + DrawNormals
    g_nvperf.outputOptions.directoryName = "HtmlReports\\demo10";

    g_nvperfReady = true;
    glfwSetWindowTitle(window, "opengl-learning demo10 - Nsight Perf: press SPACE to profile");
}

static void nvperfUpdateTitle(GLFWwindow *window)
{
    if (!g_nvperfReady)
    {
        return;
    }

    if (g_nvperf.IsCollectingReport())
    {
        g_reportWritten = false;
        const std::string title = "opengl-learning demo10 - Nsight Perf: profiling... report will be written to " + g_nvperf.outputOptions.directoryName;
        glfwSetWindowTitle(window, title.c_str());
    }
    else if (!g_reportWritten && !g_nvperf.GetLastReportDirectoryName().empty())
    {
        // 报告已生成：打印一次路径
        g_reportWritten = true;
        std::cout << "NvPerf: HTML report written to " << g_nvperf.GetLastReportDirectoryName() << std::endl;
        glfwSetWindowTitle(window, "opengl-learning demo10 - Nsight Perf: report ready, press SPACE to profile again");
    }
}
#endif

int main()
{

    GLFWwindow *window = glInitWindow();
    if (!window)
    {
        return -1;
    }

    // GL配置
    glEnable(GL_DEPTH_TEST);

    const char *normal_vertPath = "normal_shader.vs";
    const char *normal_geomPath = "normal_shader.gs";
    const char *normal_fragPath = "normal_shader.fs";
    Shader normShader(normal_vertPath, normal_geomPath, normal_fragPath);

    const char *vertPath = "shader.vs";
    const char *fragPath = "shader.fs";
    Shader shader(vertPath, fragPath);

    CubeMesh cube;

    // VAO
    GLuint VAO;
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    // POSITION VBO
    GLuint VBO_POSITION;
    glGenBuffers(1, &VBO_POSITION);
    glBindBuffer(GL_ARRAY_BUFFER, VBO_POSITION);
    glBufferData(GL_ARRAY_BUFFER, cube.getPositions().size() * sizeof(float), cube.getPositions().data(), GL_STATIC_DRAW);
    shader.use();
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void *)(0 * sizeof(float)));
    glEnableVertexAttribArray(0);
    normShader.use();
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void *)(0 * sizeof(float)));
    glEnableVertexAttribArray(0);

    // INDEX EBO
    GLuint EBO_INDEX;
    glGenBuffers(1, &EBO_INDEX);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO_INDEX);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, cube.getIndices().size() * sizeof(int), cube.getIndices().data(), GL_STATIC_DRAW);

    // normal
    GLuint VBO_NORMAL;
    glGenBuffers(1, &VBO_NORMAL);
    glBindBuffer(GL_ARRAY_BUFFER, VBO_NORMAL);
    glBufferData(GL_ARRAY_BUFFER, cube.getNormals().size() * sizeof(float), cube.getNormals().data(), GL_STATIC_DRAW);
    shader.use();
    glVertexAttribPointer(1, 3, GL_FLOAT, false, 3 * sizeof(float), (void *)(0 * sizeof(float)));
    glEnableVertexAttribArray(1);
    normShader.use();
    glVertexAttribPointer(1, 3, GL_FLOAT, false, 3 * sizeof(float), (void *)(0 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // texcoord
    GLuint VBO_TEXCOORD;
    glGenBuffers(1, &VBO_TEXCOORD);
    glBindBuffer(GL_ARRAY_BUFFER, VBO_TEXCOORD);
    glBufferData(GL_ARRAY_BUFFER, cube.getTexcoords().size() * sizeof(float), cube.getTexcoords().data(), GL_STATIC_DRAW);
    shader.use();
    glVertexAttribPointer(2, 2, GL_FLOAT, false, 2 * sizeof(float), (void *)(0 * sizeof(float)));
    glEnableVertexAttribArray(2);
    normShader.use();
    glVertexAttribPointer(2, 2, GL_FLOAT, false, 2 * sizeof(float), (void *)(0 * sizeof(float)));
    glEnableVertexAttribArray(2);

    shader.use();

    // 纹理绑定
    std::string imagePath = "assets/container.jpg";
    cube.setTexture(imagePath);
    cube.getTexture().bindTexture(shader, "u_texture", 0);

    normShader.use();

    // 变换矩阵
    glm::mat4 modelMtx = glm::mat4(1.0f);
    glm::mat4 viewMtx = glm::lookAt(glm::vec3(2, 2, 2), glm::vec3(0, 0, 0), glm::vec3(0, 1, 0));
    glm::mat4 projMtx = glm::perspective<float>(glm::pi<float>() / 3.0, WIDTH * 1.0 / HEIGHT, 1, 1000);

    glLineWidth(4.0);

#if defined(DEMO10_ENABLE_NVPERF)
    nvperfInit(window);
    glfwSetKeyCallback(window, [](GLFWwindow *, int key, int, int action, int)
                       {
                           if (key == GLFW_KEY_SPACE && action == GLFW_PRESS && g_nvperfReady)
                           {
                               g_nvperf.StartCollectionOnNextFrame();
                           } });
#endif

    // 窗口主循环
    while (!glfwWindowShouldClose(window))
    {
#if defined(DEMO10_ENABLE_NVPERF)
        if (g_nvperfReady)
        {
            if (!g_nvperf.OnFrameStart())
            {
                // 常见原因：未开启 GPU 性能计数器权限（ERR_NVGPUCTRPERM）
                glfwSetWindowTitle(window, "opengl-learning demo10 - Nsight Perf: collection failed (enable GPU counters permission or run as administrator)");
            }
        }
#endif

        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glBindVertexArray(VAO);

        // model matrix
        modelMtx = glm::rotate(modelMtx, glm::radians(0.1f), glm::vec3(1.0, 0.0, 0.0)); // 沿x轴旋转0.5度
        modelMtx = glm::rotate(modelMtx, glm::radians(0.2f), glm::vec3(0.0, 1.0, 0.0)); // 沿y轴旋转0.5度
        modelMtx = glm::rotate(modelMtx, glm::radians(0.3f), glm::vec3(0.0, 0.0, 1.0)); // 沿z轴旋转0.5度

        // projection matrix 放在循环里，因为WIDTH和HEIGHT可能会变化
        projMtx = glm::perspective<float>(glm::pi<float>() / 3.0, WIDTH * 1.0 / HEIGHT, 1, 1000);

#if defined(DEMO10_ENABLE_NVPERF)
        if (g_nvperfReady)
        {
            g_nvperf.PushRange("DrawCube");
        }
#endif
        shader.use();
        shader.setMat4Float("u_modelMtx", glm::value_ptr(modelMtx));
        shader.setMat4Float("u_viewMtx", glm::value_ptr(viewMtx));
        shader.setMat4Float("u_projMtx", glm::value_ptr(projMtx));
        glDrawElements(GL_TRIANGLES, cube.getIndices().size(), GL_UNSIGNED_INT, 0);
#if defined(DEMO10_ENABLE_NVPERF)
        if (g_nvperfReady)
        {
            g_nvperf.PopRange();
        }
#endif

#if defined(DEMO10_ENABLE_NVPERF)
        if (g_nvperfReady)
        {
            g_nvperf.PushRange("DrawNormals");
        }
#endif
        normShader.use();
        normShader.setMat4Float("u_modelMtx", glm::value_ptr(modelMtx));
        normShader.setMat4Float("u_viewMtx", glm::value_ptr(viewMtx));
        normShader.setMat4Float("u_projMtx", glm::value_ptr(projMtx));
        glDrawElements(GL_TRIANGLES, cube.getIndices().size(), GL_UNSIGNED_INT, 0);
#if defined(DEMO10_ENABLE_NVPERF)
        if (g_nvperfReady)
        {
            g_nvperf.PopRange();
        }
#endif

        GLenum err = glGetError();
        if (err != GL_NO_ERROR)
        {
            std::cerr << "OpenGL Error: " << err << std::endl;
        }

#if defined(DEMO10_ENABLE_NVPERF)
        if (g_nvperfReady)
        {
            g_nvperf.OnFrameEnd();
            nvperfUpdateTitle(window);
        }
#endif

        glfwSwapBuffers(window); // 交换缓冲
        glfwPollEvents();        // 检查并调用事件
    }

    // 释放资源
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO_POSITION);
    glDeleteBuffers(1, &VBO_NORMAL);
    glDeleteBuffers(1, &VBO_TEXCOORD);
    normShader.destroy();
    shader.destroy();

#if defined(DEMO10_ENABLE_NVPERF)
    if (g_nvperfReady)
    {
        g_nvperf.Reset();
        nv::perf::OpenGLSetDeviceClockState(g_clockInfo);
    }
#endif

    glfwTerminate();
    return 0;
}
