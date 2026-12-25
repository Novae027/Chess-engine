#pragma once
#include "board.h"

const int INFINITY_SCORE = 1000000;
const int MATE_SCORE = 100000;
const Move NO_MOVE = { 0, 0, NO_PIECE, NO_PIECE, QUIET };

extern bool useMoveOrdering;
extern int rootScore;
extern int currentDepth;

extern long long nodes;     // positions visited, for the counters in the video

extern bool useQuiescence;
extern bool useTT;
void clearTT();

bool inCheck(const Board& board);
int evaluate(const Board& board);
int minimax(Board& board, int depth, int ply);
Move findBestMove(Board& board, int depth, Move firstMove = NO_MOVE);
Move findBestMoveMinimax(Board& board, int depth);
Move think(Board& board, int timeMs, int maxDepth);


int alphaBeta(Board& board, int depth, int alpha, int beta, int ply, bool allowNull = true);

//Null move + LMR
extern bool useNullMove;
extern bool useLMR;
extern bool useCheckExtension;
bool hasPieces(const Board& board);
void makeNullMove(Board& board);


//PeSTO
extern bool usePesto;
int evaluateMaterial(const Board& board);

//Draws + endgame
extern bool useDraws;
extern bool usePassed;
extern U64 history[1024];
extern int historyCount;
bool isRepetition(const Board& board);
bool isPassed(int square, int color, U64 enemyPawns);