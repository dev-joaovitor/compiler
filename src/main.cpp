#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <sstream>
#include <stdexcept>
#include <stdio.h>
#include <iostream>
#include <GLFW/glfw3.h> // Will drag system OpenGL headers
#include <string>
#include <vector>

static void glfw_error_callback(int error, const char* description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

void LexicalAnalysis(const char *, std::vector<std::string>*);

int main(int, char**)
{
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) return 1;

    // GL 3.0 + GLSL 130
    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    // Create window with graphics context
    float main_scale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor()); // Valid on GLFW 3.3+ only
    const int screen_width = (int)(1280 * main_scale);
    const int screen_height = (int)(800 * main_scale);
    GLFWwindow* window = glfwCreateWindow(
        screen_width,
        screen_height,
        "Compiler",
        nullptr,
        nullptr
    );

    if (window == nullptr) return 1;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // Enable vsync

    // ImGui Configuration {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls

    // Colors
    ImGui::StyleColorsDark();

    // Setup scaling
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(main_scale * 2);        // Bake a fixed style scale. (until we have a solution for dynamic style scaling, changing this requires resetting Style + calling this again)
    style.FontScaleDpi = main_scale;        // Set initial font scale. (in docking branch: using io.ConfigDpiScaleFonts=true automatically overrides this for every window depending on the current monitor)

    // Setup Platform/Renderer backends
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);
    // } ImGui Configuration

    // State
    ImVec4 clear_color = ImVec4(0.149f, 0.271f, 0.502f, 1.00f);
    static char input_buffer[4096];
    static std::vector<std::string> logs;
    static std::string logs_str;
    static char logs_buffer[4096];

    while (!glfwWindowShouldClose(window))
    {
        // Event polling
        glfwPollEvents();
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0)
        {
            ImGui_ImplGlfw_Sleep(10);
            continue;
        }

        // Start frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        {
            ImGui::PushFont(nullptr, 16.0f);
            ImGui::Begin(
                "John Language Editor/Compiler",
                nullptr,
                ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
            );
            ImGui::SetWindowSize(ImVec2(screen_width, screen_height));

            ImGui::Text("Editor");
            ImGui::InputTextMultiline(
                "##Editor",
                input_buffer,
                sizeof(input_buffer),
                ImVec2(0,0),
                ImGuiInputTextFlags_WordWrap
            );

            if (ImGui::Button("Lexical Analysis")) {
                logs.clear();
                logs_str.clear();
                LexicalAnalysis(input_buffer, &logs);
                for (auto log : logs) {
                    logs_str += (log + "\n");
                }
            }
            
            ImGui::Text("Logs");
            ImGui::InputTextMultiline(
                "##Logs",
                // TODO: FIX CRASHING ON INPUT CLICK
                (char *) logs_str.data(),
                logs_str.size(),
                ImVec2(0,0),
                ImGuiInputTextFlags_WordWrap | ImGuiInputTextFlags_ReadOnly
            );

            if (ImGui::Button("Clear logs")) {
                logs.clear();
                logs_str.clear();
            }

            ImGui::PopFont();
            ImGui::End();
        }

        // Rendering
        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(clear_color.x * clear_color.w, clear_color.y * clear_color.w, clear_color.z * clear_color.w, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }


    // Cleanup
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}

std::vector<std::string> splitString(const std::string& str, char delimeter)
{
    std::vector<std::string> tokens;

    std::stringstream ss(str);
    std::string token;

    while (std::getline(ss, token, delimeter))
    {
        tokens.push_back(token);
    }
    
    return tokens;
}

static bool stringIsInteger(std::string str)
{
    try {
        int isInt = std::stoi(str);
        return true;
    } catch (std::invalid_argument i_a) {
        return false;
    }
}

void LexicalAnalysis(const char *code, std::vector<std::string>* logs_buf)
{
    logs_buf->push_back("---");
    logs_buf->push_back("Starting lexical analysis");

    std::vector<std::string> lines = splitString(code, '\n');

    unsigned int lineIndex = 1;

    for (auto line : lines)
    {
        std::vector<std::string> words = splitString(line, ' ');
        std::string lineIndicator = std::string("Line ") + std::to_string(lineIndex) + ": ";

        unsigned int wordIndex = 1;
        for (auto word : words)
        {
            logs_buf->push_back(std::string("Word ") + std::to_string(wordIndex));

            if (stringIsInteger(word)) {
                logs_buf->push_back(
                    lineIndicator
                    + std::string("(INT, ")
                    + word
                    + std::string(")")
                );
            }
            wordIndex++;
        }

        lineIndex++;
    }
    logs_buf->push_back("---");
}
