#pragma once
#include "board.h"

const int INFINITY_SCORE = 1000000;
const int MATE_SCORE = 100000;
const Move NO_MOVE = { 0, 0, NO_PIECE, NO_PIECE, QUIET };

extern long long nodes;     // positions visited, for the counters in the video

int evaluate(const Board& board);
int minimax(Board& board, int depth, int ply);
int alphaBeta(Board& board, int depth, int alpha, int beta, int ply);
Move searchRoot(Board& board, int depth, bool useAlphaBeta, int& bestScore);