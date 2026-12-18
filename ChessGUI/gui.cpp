#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>

#include <thread>
#include <atomic>
#include <vector>
#include <string>
#include <cmath>
#include <cfloat>
#include <algorithm>

#include "search.h"


Board board;
bool flipped = false;              // black at the bottom
float squareSize = 90.0f;
ImVec2 boardOrigin;                // top-left of the board on screen

int selectedSquare = -1;
std::vector<Move> targets;
Move lastMove = NO_MOVE;
std::vector<std::string> moveHistory;
Color humanSide = WHITE;
std::string gameOverText;

std::thread engineThread;
std::atomic<bool> engineThinking = false;
std::atomic<bool> engineDone = false;
Move engineMove = NO_MOVE;
int engineTimeMs = 2000;
int engineScoreWhite = 0;          // + is good for white

U64 overlay = 0;
int overlayType = 0;

ImFont* pieceFont = nullptr;

const ImU32 LIGHT_SQUARE = IM_COL32(238, 217, 181, 255);
const ImU32 DARK_SQUARE  = IM_COL32(181, 136,  99, 255);


// top-left corner of a square on screen (rank 8 at the top)
ImVec2 squarePosition(int square) {
    int file = square % 8;
    int rank = square / 8;

    int column = flipped ? 7 - file : file;
    int row    = flipped ? rank : 7 - rank;

    return ImVec2(boardOrigin.x + column * squareSize, boardOrigin.y + row * squareSize);
}

// square under a screen point, -1 if off the board
int squareAtPosition(ImVec2 point) {
    int column = (int)std::floor((point.x - boardOrigin.x) / squareSize);
    int row    = (int)std::floor((point.y - boardOrigin.y) / squareSize);
    if (column < 0 || column > 7 || row < 0 || row > 7)
        return -1;

    int file = flipped ? 7 - column : column;
    int rank = flipped ? row : 7 - row;
    return squareOf(rank, file);
}

void fillSquare(ImDrawList* draw, int square, ImU32 color) {
    ImVec2 topLeft = squarePosition(square);
    ImVec2 bottomRight(topLeft.x + squareSize, topLeft.y + squareSize);
    draw->AddRectFilled(topLeft, bottomRight, color);
}

void drawSquares(ImDrawList* draw) {
    for (int square = 0; square < 64; square++) {
        bool light = (square / 8 + square % 8) % 2 == 1;   // a1 is dark
        fillSquare(draw, square, light ? LIGHT_SQUARE : DARK_SQUARE);
    }

    // a-h along the bottom, 1-8 on the left
    ImU32 labelColor = IM_COL32(60, 60, 60, 255);
    for (int i = 0; i < 8; i++) {
        int bottomSquare = flipped ? squareOf(7, 7 - i) : squareOf(0, i);
        int leftSquare   = flipped ? squareOf(i, 7) : squareOf(i, 0);

        std::string fileLabel(1, char('a' + bottomSquare % 8));
        std::string rankLabel(1, char('1' + leftSquare / 8));

        ImVec2 bottom = squarePosition(bottomSquare);
        ImVec2 left   = squarePosition(leftSquare);

        draw->AddText(ImVec2(bottom.x + squareSize - 12, bottom.y + squareSize - 18), labelColor, fileLabel.c_str());
        draw->AddText(ImVec2(left.x + 3, left.y + 2), labelColor, rankLabel.c_str());
    }
}


void loadFonts() { ImGui::GetIO().Fonts->AddFontDefault(); }
void drawPieces(ImDrawList* draw) {}
void drawHighlights(ImDrawList* draw) {}


void resetGame() {
    loadFEN(board, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}
void playMove(const Move& move) {}
void handleClick(int square) {}


void updateEngine() {}


void drawOverlayControls() {}
void drawPanel() {}


void drawBoardWindow() {
    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::Begin("Board", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar);

    boardOrigin = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    // invisible button over the board to catch clicks
    ImGui::InvisibleButton("board", ImVec2(8 * squareSize, 8 * squareSize));
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
        handleClick(squareAtPosition(ImGui::GetMousePos()));

    drawSquares(draw);
    drawHighlights(draw);      // under the pieces
    drawPieces(draw);

    ImGui::End();
}


int main() {
    initLeaperTables();
    initMagics();
    // initZobrist();       // enable once hashing is added
    resetGame();

    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(1280, 820, "Chess Engine", nullptr, nullptr);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    loadFonts();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        updateEngine();
        drawBoardWindow();
        drawPanel();

        ImGui::Render();
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        glClearColor(0.10f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    if (engineThread.joinable()) engineThread.join();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}