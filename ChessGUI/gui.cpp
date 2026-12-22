#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <cstdio>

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
#include <filesystem>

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


// chess symbols in UTF-8: pawn, knight, bishop, rook, queen, king
const char* PIECE_SYMBOL[6] = {
    "\xE2\x99\x9F", "\xE2\x99\x9E", "\xE2\x99\x9D",
    "\xE2\x99\x9C", "\xE2\x99\x9B", "\xE2\x99\x9A"
};

void loadFonts() {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->AddFontDefault();

    // large font with only the chess symbols
    static const ImWchar chessSymbols[] = { 0x2654, 0x265F, 0 };
    pieceFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\seguisym.ttf", 80.0f, nullptr, chessSymbols);
}

GLuint pieceTexture[12];

GLuint loadTexture(const char* path) {
    int width, height, channels;
    unsigned char* pixels = stbi_load(path, &width, &height, &channels, 4);
    if (!pixels) {
        printf("could not load %s\n", path);
        return 0;
    }

    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

    stbi_image_free(pixels);
    return texture;
}

// same order as the piece enum: WP WN WB WR WQ WK BP BN BB BR BQ BK
const char* PIECE_FILE[12] = { "wP", "wN", "wB", "wR", "wQ", "wK", "bP", "bN", "bB", "bR", "bQ", "bK" };



void loadPieceImages() {
    // pieces/ sits next to this source file
    std::string folder = std::filesystem::path(__FILE__).parent_path().string() + "/pieces/";

    for (int piece = 0; piece < 12; piece++) {
        std::string path = folder + PIECE_FILE[piece] + ".png";
        pieceTexture[piece] = loadTexture(path.c_str());
    }
}

void drawPiece(ImDrawList* draw, int piece, int square) {
    ImVec2 corner = squarePosition(square);
    ImVec2 end(corner.x + squareSize, corner.y + squareSize);
    draw->AddImage((ImTextureID)(intptr_t)pieceTexture[piece], corner, end);
}
void drawPieces(ImDrawList* draw) {
    for (int piece = 0; piece < 12; piece++) {
        U64 bb = board.pieces[piece];
        while (bb)
            drawPiece(draw, piece, popLowest(bb));
    }
}

void drawHighlights(ImDrawList* draw) {
    if (lastMove.from != lastMove.to) {
        fillSquare(draw, lastMove.from, IM_COL32(205, 210, 106, 160));
        fillSquare(draw, lastMove.to,   IM_COL32(205, 210, 106, 160));
    }

    if (selectedSquare != -1)
        fillSquare(draw, selectedSquare, IM_COL32(100, 160, 230, 170));

    U64 bb = overlay;
    while (bb)
        fillSquare(draw, popLowest(bb), IM_COL32(230, 60, 60, 120));

    // dots on the squares the selected piece can move to
    for (const Move& move : targets) {
        ImVec2 corner = squarePosition(move.to);
        ImVec2 centre(corner.x + squareSize / 2, corner.y + squareSize / 2);
        draw->AddCircleFilled(centre, squareSize * 0.15f, IM_COL32(40, 40, 40, 110));
    }
}


bool isLegal(const Move& move) {
    Board copy = board;
    return makeMove(copy, move);
}

std::vector<Move> legalMovesFrom(int square) {
    std::vector<Move> result;
    MoveList list;
    generateMoves(board, list);

    for (int i = 0; i < list.count; i++) {
        if (list.moves[i].from == square && isLegal(list.moves[i]))
            result.push_back(list.moves[i]);
    }
    return result;
}

bool hasLegalMove() {
    MoveList list;
    generateMoves(board, list);
    for (int i = 0; i < list.count; i++) {
        if (isLegal(list.moves[i]))
            return true;
    }
    return false;
}


void checkGameOver() {
    if (hasLegalMove())
        return;

    if (!inCheck(board))
        gameOverText = "Stalemate: draw";
    else if (board.side == WHITE)
        gameOverText = "Checkmate: Black wins";
    else
        gameOverText = "Checkmate: White wins";
}

void resetGame() {
    loadFEN(board, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    // historyCount = 0;    // enable once repetition detection is added
    // clearTT();           // enable once the transposition table is added

    moveHistory.clear();
    lastMove = NO_MOVE;
    selectedSquare = -1;
    targets.clear();
    gameOverText.clear();
}

void playMove(const Move& move) {
    // history[historyCount++] = board.hash;     // enable with repetition detection
    makeMove(board, move);

    lastMove = move;
    moveHistory.push_back(moveToString(move));
    selectedSquare = -1;
    targets.clear();
    checkGameOver();
}

void handleClick(int square) {
    if (square == -1 || !gameOverText.empty())
        return;
    if (engineThinking)
        return;

    // clicked a target: play it (always promote to a queen)
    for (const Move& move : targets) {
        if (move.to != square)
            continue;

        bool isPromotion = move.promotion != NO_PIECE;
        bool isQueen = move.promotion == WQ || move.promotion == BQ;
        if (isPromotion && !isQueen)
            continue;

        playMove(move);
        return;
    }

    // otherwise select the piece on this square
    int piece = pieceOccupation(board, square);
    bool ownPiece = piece != NO_PIECE && (piece < 6) == (board.side == WHITE);

    if (ownPiece) {
        selectedSquare = square;
        targets = legalMovesFrom(square);
    }
    else {
        selectedSquare = -1;
        targets.clear();
    }
}


void startEngine() {
    engineThinking = true;
    engineDone = false;

    Board copy = board;            // the engine searches its own copy
    engineThread = std::thread([copy]() mutable {
        engineMove = think(copy, engineTimeMs, 64);
        engineDone = true;
    });
}

// called every frame
void updateEngine() {
    if (engineDone) {
        engineThread.join();
        engineDone = false;
        engineThinking = false;

        // rootScore is from the engine's side, convert to white's view
        engineScoreWhite = (board.side == WHITE) ? rootScore : -rootScore;

        playMove(engineMove);
        return;
    }

    bool enginesTurn = board.side != humanSide;
    if (enginesTurn && !engineThinking && gameOverText.empty())
        startEngine();
}

void updateOverlay() {
    overlay = 0;
    if (selectedSquare == -1)
        return;

    int square = selectedSquare;
    U64 occupied = board.occupied[2];

    if (overlayType == 1) overlay = knightAttacks[square];
    if (overlayType == 2) overlay = kingAttacks[square];
        int piece = pieceOccupation(board, square);
    Color color = (piece < 6) ? WHITE : BLACK;

    if (overlayType == 3) overlay = pawnAttacks[color][square];
    if (overlayType == 4) overlay = rookMask[square];
    if (overlayType == 5) overlay = rookAttacks(square, occupied);
    if (overlayType == 6) overlay = bishopAttacks(square, occupied);
    if (overlayType == 7) overlay = queenAttacks(square, occupied);
}

void drawOverlayControls() {
    ImGui::Separator();
    ImGui::Text("Show bitboard for selected square");

    const char* names[] = { "Nothing", "Knight attacks", "King attacks", "White pawn attacks",
                            "Rook mask", "Rook attacks (magic)", "Bishop attacks (magic)", "Queen attacks" };
    ImGui::Combo("##overlay", &overlayType, names, 8);

    updateOverlay();
}



std::string scoreText(int score) {
    if (std::abs(score) > MATE_SCORE - 1000) {
        int movesToMate = (MATE_SCORE - std::abs(score) + 1) / 2;
        return (score > 0 ? "M" : "-M") + std::to_string(movesToMate);
    }
    char text[32];
    snprintf(text, sizeof(text), "%+.2f", score / 100.0);
    return text;
}

void drawEvalBar() {
    float width = 28.0f;
    float height = 8 * squareSize;
    ImVec2 top = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    // full bar at +-10 pawns
    float amount = std::clamp(engineScoreWhite, -1000, 1000) / 1000.0f;
    if (std::abs(engineScoreWhite) > MATE_SCORE - 1000)
        amount = (engineScoreWhite > 0) ? 1.0f : -1.0f;
    float whitePart = 0.5f + amount * 0.5f;

    draw->AddRectFilled(top, ImVec2(top.x + width, top.y + height), IM_COL32(40, 40, 40, 255));
    draw->AddRectFilled(ImVec2(top.x, top.y + height * (1 - whitePart)),
                        ImVec2(top.x + width, top.y + height), IM_COL32(235, 235, 235, 255));

    ImGui::Dummy(ImVec2(width, height));
}

void drawPanel() {
    ImGui::SetNextWindowPos(ImVec2(8 * squareSize + 40, 10), ImGuiCond_FirstUseEver);
    ImGui::Begin("Engine", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

    drawEvalBar();
    ImGui::SameLine();
    ImGui::BeginGroup();

    ImGui::Text("Eval:   %s", scoreText(engineScoreWhite).c_str());
    ImGui::Text("Depth:  %d", currentDepth);
    ImGui::Text("Nodes:  %lld", nodes);
    ImGui::Text("Status: %s", engineThinking ? "thinking..." : "your move");
    if (!gameOverText.empty())
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", gameOverText.c_str());

    ImGui::Separator();
    ImGui::SliderInt("ms per move", &engineTimeMs, 100, 10000);
    ImGui::Checkbox("Flip board", &flipped);

    // the engine thread is using the board while it thinks
    ImGui::BeginDisabled(engineThinking);
    if (ImGui::Button("New game (I'm white)")) { humanSide = WHITE; flipped = false; resetGame(); }
    if (ImGui::Button("New game (I'm black)")) { humanSide = BLACK; flipped = true;  resetGame(); }
    ImGui::EndDisabled();

    ImGui::Separator();
    ImGui::Text("Moves");
    ImGui::BeginChild("moves", ImVec2(260, 200), true);
    for (size_t i = 0; i < moveHistory.size(); i += 2) {
        std::string line = std::to_string(i / 2 + 1) + ". " + moveHistory[i];
        if (i + 1 < moveHistory.size())
            line += "  " + moveHistory[i + 1];
        ImGui::TextUnformatted(line.c_str());
    }
    ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();

    drawOverlayControls();

    ImGui::EndGroup();
    ImGui::End();
}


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
    initZobrist();

    clearTT();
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
    loadPieceImages();
   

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