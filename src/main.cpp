#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <regex>
#include <stdio.h>
#include <GLFW/glfw3.h>
#include <string>
#include <string_view>
#include <algorithm>
#include <vector>

struct LanguageDefinition
{
    static inline const std::vector<std::string> operators{
        "==", ">=", "<=", "!=", "||", "&&", "+=", "-=", "/=", "*=", "++", "--",
        "+", "-", "*", "/", ">", "<", "=", "%", "!"
    };

    static inline const std::vector<std::string> delimiters{
        "//", "/*", "(", ")", "[", "]", "{", "}", ",", ";", ".", "\"", "'", ":"
    };

    static inline const std::vector<std::string> reserved_words{
        "int", "double", "boolean", "string", "void", "if", "else", "for", 
        "while", "switch", "case", "public", "private", "var", "class", 
        "main", "herdar", "assinar", "agilizador", "break", "continue", 
        "new", "return", "import", "error", "igor" // igor -> thread
    };

    static inline const std::regex identifier_pattern{"[a-zA-Z_][a-zA-Z0-9_]*"};
};

class LexicalScanner
{
public:
    LexicalScanner(
        std::string_view source,
        std::vector<std::string>* logs
    ) : code(source),
        logs_buf(logs) {}

    void scan()
    {
        logHeader();

        while (hasMoreCharacters())
        {
            if (trySkipWhitespaceAndNewlines()) continue;
            if (tryConsumeComments()) continue;
            if (tryConsumeStringLiteral()) continue;
            if (tryConsumeOperatorOrDelimiter()) continue;
            if (tryConsumeWord()) continue;
            if (tryConsumeNumber()) continue;

            consumeInvalidCharacter();
        }

        logFooter();
    }

private:
    std::string_view code;
    std::vector<std::string>* logs_buf;
    size_t cursor = 0;
    unsigned int line = 1;
    unsigned int wordCount = 1;

    bool hasMoreCharacters() const
    {
        return cursor < code.length();
    }

    std::string_view remainingCode() const
    {
        return code.substr(cursor);
    }

    bool trySkipWhitespaceAndNewlines()
    {
        if (!std::isspace(code[cursor])) return false;

        if (code[cursor] == '\n') {
            line++;
            wordCount = 1;
        }

        cursor++;
        return true;
    }

    bool tryConsumeComments()
    {
        auto view = remainingCode();

        if (view.starts_with("//")) {
            consumeSingleLineComment();
            return true;
        }

        if (view.starts_with("/*")) {
            consumeMultiLineComment();
            return true;
        }

        return false;
    }

    void consumeSingleLineComment()
    {
        size_t end = code.find('\n', cursor);
        logAction("COMMENT", "Skipping rest of the line");
        cursor = (end == std::string_view::npos) ? code.length() : end;
    }

    void consumeMultiLineComment()
    {
        size_t end = code.find("*/", cursor + 2);

        if (end == std::string_view::npos) {
            logAction("ERROR", "Unclosed comment");
            cursor = code.length();
            return;
        }

        logAction("MULTILINE COMMENT", "Skipping until closed");
        updateLineCount(cursor, end + 2);
        cursor = end + 2;
    }

    bool tryConsumeStringLiteral()
    {
        char quote = code[cursor];
        if (quote != '"' && quote != '\'') return false;

        size_t start = cursor++;

        while (hasMoreCharacters() && code[cursor] != quote) {
            if (code[cursor] == '\n') line++;
            cursor++;
        }

        if (hasMoreCharacters()) cursor++;

        logToken("STRING_LITERAL", std::string(code.substr(start, cursor - start)));
        return true;
    }

    bool tryConsumeOperatorOrDelimiter()
    {
        std::string match = findLongestMatch(LanguageDefinition::operators);

        if (!match.empty()) {
            logToken("OPERATOR", match);
            cursor += match.length();
            return true;
        }

        match = findLongestMatch(LanguageDefinition::delimiters);

        if (!match.empty()) {
            logToken("DELIMITER", match);
            cursor += match.length();
            return true;
        }

        return false;
    }

    bool tryConsumeWord()
    {
        if (!std::isalpha(code[cursor]) && code[cursor] != '_') return false;

        size_t start = cursor;
        while (hasMoreCharacters() && (std::isalnum(code[cursor]) || code[cursor] == '_')) {
            cursor++;
        }

        std::string word(code.substr(start, cursor - start));

        if (isReserved(word)) {
            logToken("RESERVED", word);
        } else {
            logToken("IDENTIFIER", word);
        }

        return true;
    }

    bool tryConsumeNumber()
    {
        if (!std::isdigit(code[cursor])) return false;

        size_t start = cursor;
        bool isReal = false;

        while (hasMoreCharacters() && (std::isdigit(code[cursor]) || code[cursor] == '.')) {
            if (code[cursor] == '.') {
                if (isReal) break;
                isReal = true;
            }
            cursor++;
        }

        logToken(isReal ? "REAL" : "INT", std::string(code.substr(start, cursor - start)));
        return true;
    }

    void consumeInvalidCharacter()
    {
        logToken("INVALID", std::string(1, code[cursor++]));
    }

    std::string findLongestMatch(const std::vector<std::string>& collection)
    {
        std::string longest = "";
        auto view = remainingCode();

        for (const auto& item : collection) {
            if (view.starts_with(item) && item.length() > longest.length()) {
                longest = item;
            }
        }

        return longest;
    }

    bool isReserved(const std::string& word) const
    {
        auto& res = LanguageDefinition::reserved_words;

        return std::find(res.begin(), res.end(), word) != res.end();
    }

    void updateLineCount(size_t start, size_t end)
    {
        for (size_t i = start; i < end; ++i) {
            if (code[i] == '\n') line++;
        }
    }

    void logToken(const std::string& type, const std::string& value)
    {
        logs_buf->push_back("L" + std::to_string(line) + "W" + std::to_string(wordCount++) + ": (" + type + ", " + value + ")");
    }

    void logAction(const std::string& type, const std::string& message)
    {
        logs_buf->push_back("L" + std::to_string(line) + ": " + type + " " + message);
    }

    void logHeader()
    {
        logs_buf->push_back("---");
        logs_buf->push_back("Starting lexical analysis");
    }

    void logFooter()
    {
        logs_buf->push_back("---");
    }
};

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

                LexicalScanner scanner(input_buffer, &logs);
                scanner.scan();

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

void LexicalAnalysis(const char *code, std::vector<std::string>* logs_buf)
{
    LexicalScanner scanner(code, logs_buf);
    scanner.scan();
}

