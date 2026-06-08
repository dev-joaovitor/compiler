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

enum class TokenType
{
    Reserved, Identifier, Operator, Delimiter, Int, Real, StringLiteral, Invalid
};

struct Token
{
    TokenType type;
    std::string value;
    unsigned int line;
    unsigned int col; // word index on the line, matches the lexer's W-count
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

    const std::vector<Token>& getTokens() const
    {
        return tokens;
    }

private:
    std::string_view code;
    std::vector<std::string>* logs_buf;
    std::vector<Token> tokens;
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

        logToken(TokenType::StringLiteral, std::string(code.substr(start, cursor - start)));
        return true;
    }

    bool tryConsumeOperatorOrDelimiter()
    {
        std::string match = findLongestMatch(LanguageDefinition::operators);

        if (!match.empty()) {
            logToken(TokenType::Operator, match);
            cursor += match.length();
            return true;
        }

        match = findLongestMatch(LanguageDefinition::delimiters);

        if (!match.empty()) {
            logToken(TokenType::Delimiter, match);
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
            logToken(TokenType::Reserved, word);
        } else {
            logToken(TokenType::Identifier, word);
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

        logToken(isReal ? TokenType::Real : TokenType::Int, std::string(code.substr(start, cursor - start)));
        return true;
    }

    void consumeInvalidCharacter()
    {
        logToken(TokenType::Invalid, std::string(1, code[cursor++]));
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

    void logToken(TokenType type, const std::string& value)
    {
        tokens.push_back({type, value, line, wordCount});
        logs_buf->push_back("L" + std::to_string(line) + "W" + std::to_string(wordCount++) + ": (" + typeName(type) + ", " + value + ")");
    }

    static std::string typeName(TokenType type)
    {
        switch (type) {
            case TokenType::Reserved:      return "RESERVED";
            case TokenType::Identifier:    return "IDENTIFIER";
            case TokenType::Operator:      return "OPERATOR";
            case TokenType::Delimiter:     return "DELIMITER";
            case TokenType::Int:           return "INT";
            case TokenType::Real:          return "REAL";
            case TokenType::StringLiteral: return "STRING_LITERAL";
            case TokenType::Invalid:       return "INVALID";
        }
        return "INVALID";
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

class SyntacticAnalyzer
{
public:
    SyntacticAnalyzer(
        const std::vector<Token>& tokens,
        std::vector<std::string>* logs
    ) : toks(tokens),
        logs_buf(logs) {}

    void analyze()
    {
        logHeader();

        try {
            checkDelimiterBalance();
            parseProgram();
            logs_buf->push_back("Syntax OK");
        } catch (const ParseError&) {
            logs_buf->push_back("L" + std::to_string(errorLine) + ": SYNTAX ERROR " + errorMsg);
            logs_buf->push_back("Parse aborted");
        }

        logFooter();
    }

private:
    struct ParseError {};

    const std::vector<Token>& toks;
    std::vector<std::string>* logs_buf;
    size_t pos = 0;
    unsigned int errorLine = 1;
    std::string errorMsg;
    Token eofTok{TokenType::Invalid, "", 0, 0};

    // --- Cursor helpers ---

    bool atEnd() const
    {
        return pos >= toks.size();
    }

    const Token& peek() const
    {
        return atEnd() ? eofTok : toks[pos];
    }

    const Token& advance()
    {
        if (!atEnd()) pos++;
        return toks[pos - 1];
    }

    bool checkType(TokenType type) const
    {
        return !atEnd() && peek().type == type;
    }

    bool checkVal(const std::string& value) const
    {
        return !atEnd() && peek().value == value;
    }

    bool matchVal(const std::string& value)
    {
        if (!checkVal(value)) return false;
        advance();
        return true;
    }

    bool matchAny(std::initializer_list<std::string> values)
    {
        for (const auto& value : values) {
            if (checkVal(value)) {
                advance();
                return true;
            }
        }
        return false;
    }

    void expectVal(const std::string& value, const std::string& message)
    {
        if (checkVal(value)) {
            advance();
            return;
        }
        error(message);
    }

    void expectType(TokenType type, const std::string& message)
    {
        if (checkType(type)) {
            advance();
            return;
        }
        error(message);
    }

    [[noreturn]] void errorAt(unsigned int atLine, const std::string& message)
    {
        errorLine = atLine;
        errorMsg = message;
        throw ParseError{};
    }

    [[noreturn]] void error(const std::string& message)
    {
        if (atEnd()) {
            errorAt(lastLine(), message + ", got end of input");
        }
        errorAt(peek().line, message + ", got '" + peek().value + "'");
    }

    unsigned int lastLine() const
    {
        return toks.empty() ? 1 : toks.back().line;
    }

    bool isType(const std::string& word) const
    {
        return word == "int" || word == "double" || word == "boolean"
            || word == "string" || word == "void";
    }

    bool isModifier(const std::string& word) const
    {
        return word == "public" || word == "private";
    }

    bool startsDeclaration() const
    {
        if (atEnd()) return false;
        const std::string& v = peek().value;
        return isModifier(v) || isType(v) || v == "var";
    }

    // --- Delimiter balancer {[()]} ---

    void checkDelimiterBalance()
    {
        std::vector<Token> stack;

        for (const auto& tok : toks) {
            if (tok.type != TokenType::Delimiter) continue;

            if (tok.value == "(" || tok.value == "[" || tok.value == "{") {
                stack.push_back(tok);
            } else if (tok.value == ")" || tok.value == "]" || tok.value == "}") {
                if (stack.empty()) {
                    errorAt(tok.line, "unmatched closing '" + tok.value + "'");
                }
                const std::string& open = stack.back().value;
                if ((tok.value == ")" && open != "(")
                    || (tok.value == "]" && open != "[")
                    || (tok.value == "}" && open != "{")) {
                    errorAt(tok.line, "mismatched '" + open + "' closed by '" + tok.value + "'");
                }
                stack.pop_back();
            }
        }

        if (!stack.empty()) {
            errorAt(stack.back().line, "unclosed '" + stack.back().value + "'");
        }
    }

    // --- Grammar ---

    void parseProgram()
    {
        while (!atEnd()) {
            parseTopLevel();
        }
    }

    void parseTopLevel()
    {
        if (checkVal("class")) {
            parseClass();
            return;
        }
        if (startsDeclaration()) {
            parseDeclaration();
            return;
        }
        parseStatement();
    }

    void parseClass()
    {
        expectVal("class", "expected 'class'");
        expectType(TokenType::Identifier, "expected class name");
        if (matchVal("herdar")) {
            expectType(TokenType::Identifier, "expected base class name after 'herdar'");
        }
        expectVal("{", "expected '{' to open class body");
        while (!checkVal("}") && !atEnd()) {
            parseMember();
        }
        expectVal("}", "expected '}' to close class body");
    }

    void parseMember()
    {
        parseDeclaration();
    }

    // [ modifier ] ( "var" identifier | type identifier ( method | varTail ) )
    void parseDeclaration()
    {
        matchAny({"public", "private"});

        if (matchVal("var")) {
            expectType(TokenType::Identifier, "expected identifier after 'var'");
            if (matchVal("=")) parseExpression();
            expectVal(";", "expected ';' after declaration");
            return;
        }

        if (!isType(peek().value)) {
            error("expected a type to begin a declaration");
        }
        advance(); // type
        expectType(TokenType::Identifier, "expected name after type");

        if (checkVal("(")) {
            parseMethodRest();
            return;
        }

        if (matchVal("=")) parseExpression();
        expectVal(";", "expected ';' after declaration");
    }

    void parseMethodRest()
    {
        expectVal("(", "expected '(' after method name");
        if (!checkVal(")")) {
            parseParam();
            while (matchVal(",")) {
                parseParam();
            }
        }
        expectVal(")", "expected ')' after parameters");
        parseBlock();
    }

    void parseParam()
    {
        if (!isType(peek().value)) {
            error("expected parameter type");
        }
        advance(); // type
        expectType(TokenType::Identifier, "expected parameter name");
    }

    void parseBlock()
    {
        expectVal("{", "expected '{' to open block");
        while (!checkVal("}") && !atEnd()) {
            parseStatement();
        }
        expectVal("}", "expected '}' to close block");
    }

    void parseStatement()
    {
        if (checkVal("if")) { parseIf(); return; }
        if (checkVal("for")) { parseFor(); return; }
        if (checkVal("while")) { parseWhile(); return; }
        if (checkVal("switch")) { parseSwitch(); return; }
        if (checkVal("return")) { parseReturn(); return; }
        if (checkVal("break")) { advance(); expectVal(";", "expected ';' after 'break'"); return; }
        if (checkVal("continue")) { advance(); expectVal(";", "expected ';' after 'continue'"); return; }
        if (checkVal("{")) { parseBlock(); return; }
        if (startsDeclaration()) { parseDeclaration(); return; }

        parseExpression();
        expectVal(";", "expected ';' after expression");
    }

    void parseIf()
    {
        expectVal("if", "expected 'if'");
        expectVal("(", "expected '(' after 'if'");
        parseExpression();
        expectVal(")", "expected ')' after condition");
        parseStatement();
        if (matchVal("else")) {
            parseStatement();
        }
    }

    void parseWhile()
    {
        expectVal("while", "expected 'while'");
        expectVal("(", "expected '(' after 'while'");
        parseExpression();
        expectVal(")", "expected ')' after condition");
        parseStatement();
    }

    void parseFor()
    {
        expectVal("for", "expected 'for'");
        expectVal("(", "expected '(' after 'for'");

        // initializer
        if (matchVal(";")) {
            // empty
        } else if (startsDeclaration()) {
            parseDeclaration(); // consumes its own ';'
        } else {
            parseExpression();
            expectVal(";", "expected ';' after for-initializer");
        }

        // condition
        if (!checkVal(";")) parseExpression();
        expectVal(";", "expected ';' after for-condition");

        // update
        if (!checkVal(")")) parseExpression();
        expectVal(")", "expected ')' after for-update");

        parseStatement();
    }

    void parseSwitch()
    {
        expectVal("switch", "expected 'switch'");
        expectVal("(", "expected '(' after 'switch'");
        parseExpression();
        expectVal(")", "expected ')' after switch expression");
        expectVal("{", "expected '{' to open switch body");
        while (!checkVal("}") && !atEnd()) {
            expectVal("case", "expected 'case' or '}'");
            parseExpression();
            expectVal(":", "expected ':' after case label");
            while (!checkVal("case") && !checkVal("}") && !atEnd()) {
                parseStatement();
            }
        }
        expectVal("}", "expected '}' to close switch body");
    }

    void parseReturn()
    {
        expectVal("return", "expected 'return'");
        if (!checkVal(";")) parseExpression();
        expectVal(";", "expected ';' after 'return'");
    }

    // --- Expressions (precedence low -> high) ---

    void parseExpression()
    {
        parseAssignment();
    }

    void parseAssignment()
    {
        parseLogicOr();
        if (matchAny({"=", "+=", "-=", "*=", "/="})) {
            parseAssignment();
        }
    }

    void parseLogicOr()
    {
        parseLogicAnd();
        while (matchVal("||")) parseLogicAnd();
    }

    void parseLogicAnd()
    {
        parseEquality();
        while (matchVal("&&")) parseEquality();
    }

    void parseEquality()
    {
        parseComparison();
        while (matchAny({"==", "!="})) parseComparison();
    }

    void parseComparison()
    {
        parseTerm();
        while (matchAny({"<", ">", "<=", ">="})) parseTerm();
    }

    void parseTerm()
    {
        parseFactor();
        while (matchAny({"+", "-"})) parseFactor();
    }

    void parseFactor()
    {
        parseUnary();
        while (matchAny({"*", "/", "%"})) parseUnary();
    }

    void parseUnary()
    {
        if (matchAny({"!", "-", "++", "--"})) {
            parseUnary();
            return;
        }
        parsePostfix();
    }

    void parsePostfix()
    {
        parsePrimary();
        while (true) {
            if (matchAny({"++", "--"})) continue;
            if (matchVal("(")) {
                if (!checkVal(")")) {
                    parseExpression();
                    while (matchVal(",")) parseExpression();
                }
                expectVal(")", "expected ')' after arguments");
                continue;
            }
            if (matchVal(".")) {
                expectType(TokenType::Identifier, "expected member name after '.'");
                continue;
            }
            break;
        }
    }

    void parsePrimary()
    {
        if (checkType(TokenType::Int) || checkType(TokenType::Real)
            || checkType(TokenType::StringLiteral)) {
            advance();
            return;
        }
        if (matchVal("new")) {
            expectType(TokenType::Identifier, "expected type name after 'new'");
            expectVal("(", "expected '(' after 'new' type");
            if (!checkVal(")")) {
                parseExpression();
                while (matchVal(",")) parseExpression();
            }
            expectVal(")", "expected ')' after arguments");
            return;
        }
        if (checkType(TokenType::Identifier)) {
            advance();
            return;
        }
        if (matchVal("(")) {
            parseExpression();
            expectVal(")", "expected ')' after expression");
            return;
        }
        error("expected an expression");
    }

    void logHeader()
    {
        logs_buf->push_back("---");
        logs_buf->push_back("Starting syntactic analysis");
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

            ImGui::SameLine();

            if (ImGui::Button("Syntactic Analysis")) {
                logs.clear();
                logs_str.clear();

                LexicalScanner scanner(input_buffer, &logs);
                scanner.scan();

                logs.clear(); // drop lexer output, show only parser results

                SyntacticAnalyzer parser(scanner.getTokens(), &logs);
                parser.analyze();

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

void SyntacticAnalysis(const char *code, std::vector<std::string>* logs_buf)
{
    LexicalScanner scanner(code, logs_buf);
    scanner.scan();
    logs_buf->clear();

    SyntacticAnalyzer parser(scanner.getTokens(), logs_buf);
    parser.analyze();
}

