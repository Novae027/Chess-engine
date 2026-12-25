#include "search.h"
#include <iostream>
#include <chrono>
#include <algorithm>


long long startTime = 0;
int timeLimitMs = 0;          // 0 = no limit
bool stopSearch = false;
        
int rootScore = 0;    // score of the last finished root search
int currentDepth = 0;

bool useNullMove = true;
bool useLMR = true;
bool useCheckExtension = true;



bool useDraws = true;

U64 history[1024];       // hashes of the positions before the current one
int historyCount = 0;

// a capture or pawn move resets halfmoveClock, and nothing before it can repeat
bool isRepetition(const Board& board) {
    int oldest = std::max(0, historyCount - board.halfmoveClock);
    for (int i = historyCount - 1; i >= oldest; i--) {
        if (history[i] == board.hash) return true;
    }
    return false;
}


// false when the side to move only has pawns and a king
bool hasPieces(const Board& board) {
    int first = (board.side == WHITE) ? WN : BN;
    for (int i = first; i < first + 4; i++) {      // knight, bishop, rook, queen
        if (board.pieces[i]) return true;
    }
    return false;
}

void makeNullMove(Board& board) {
    if (board.enPassant != -1) board.hash ^= enPassantKeys[board.enPassant];
    board.enPassant = -1;
    board.side = (board.side == WHITE) ? BLACK : WHITE;
    board.hash ^= sideKey;
}



long long nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}


void checkTime() {
    if (timeLimitMs > 0 && nodes % 2048 == 0 && nowMs() - startTime >= timeLimitMs)
        stopSearch = true;
}

bool sameMove(const Move& a, const Move& b) {
    return a.from == b.from && a.to == b.to && a.promotion == b.promotion;
}

long long nodes = 0;

const int PIECE_VALUE[6] = { 100, 300, 300, 500, 900, 0 };   // P N B R Q K 

bool inCheck(const Board& board) {
    U64 king = board.pieces[(board.side == WHITE) ? WK : BK];
    Color enemy = (board.side == WHITE) ? BLACK : WHITE;
    return isSquareAttacked(board, popLowest(king), enemy);
}

int evaluateMaterial(const Board& board) {
    int eval = 0;

    for (int i = 0; i < 5; i++) {
       eval += countBits(board.pieces[i]) * PIECE_VALUE[i];
    }
    for (int i = 6; i < 11; i++) {
        eval -= countBits(board.pieces[i]) * PIECE_VALUE[i - 6];
    }

    if (board.side == WHITE)return eval;
    return -eval;

}


//not used just for comparing
int minimax(Board& board, int depth, int ply) {
    nodes++;
    if (depth == 0)return evaluate(board);

    MoveList currmoves;

    generateMoves(board, currmoves);
    int bestscore = -INFINITY_SCORE;
    int legalmoves = 0;
    int score = 0;
    for (int i = 0; i < currmoves.count; i++) {

        Board next = board;
        if (!makeMove(next, currmoves.moves[i])) continue;
        legalmoves++;

        score = -minimax(next, depth - 1, ply + 1);

        if (score > bestscore) {
            bestscore = score;
        }

    }
    if (legalmoves == 0) {
        if (inCheck(board)) {
            return -MATE_SCORE + ply;
        }
        else {
            return 0;
        }
    }
    return bestscore;
   
}
Move findBestMoveMinimax(Board& board, int depth) {
    MoveList currmoves;
    generateMoves(board, currmoves);

    Move bestMove = currmoves.moves[0];
    int bestScore = -INFINITY_SCORE;

    for (int i = 0; i < currmoves.count; i++) {
        Board next = board;
        if (!makeMove(next, currmoves.moves[i])) continue;

        int score = -minimax(next, depth - 1, 1);

        if (score > bestScore) {
            bestScore = score;
            bestMove = currmoves.moves[i];
        }
    }

    return bestMove;
}




//MOVE ORDERING FUNCTIONS 

bool useMoveOrdering = true;      // switch off to compare node counts
Move killers[64][2];              // 2 quiet moves per ply that caused a cutoff

void pickBest(MoveList& list, int scores[], int start) {
    int best = start;
    for (int i = start + 1; i < list.count; i++) {
        if (scores[i] > scores[best]) best = i;
    }
    std::swap(list.moves[start], list.moves[best]);
    std::swap(scores[start], scores[best]);
}

int scoreMove(Board& board, const Move& move, int ply, Move ttMove = NO_MOVE) {
    if (sameMove(move, ttMove)) return 20000;     // best move from an earlier search

    if (move.flag == CAPTURE || move.flag == EN_PASSANT) {
        int victim = (move.flag == EN_PASSANT) ? WP : pieceOccupation(board, move.to) % 6;
        int attacker = move.piece % 6;
        return 10000 + 10 * PIECE_VALUE[victim] - PIECE_VALUE[attacker];
    }
    if (move.promotion != NO_PIECE) return 9500;
    if (sameMove(move, killers[ply][0])) return 9000;
    if (sameMove(move, killers[ply][1])) return 8000;
    return 0;
}

void storeKiller(const Move& move, int ply) {
    if (sameMove(move, killers[ply][0])) return;
    killers[ply][1] = killers[ply][0];
    killers[ply][0] = move;
}




//TRANSPOSTION TABLES

bool useQuiescence = true;
bool useTT = true;

enum TTFlag { EXACT, LOWER, UPPER };//exact is for the true value of minimax, lower is the lower bound if its above beta , upper if its less than alpha bad move

struct TTEntry {
    U64 key;
    int depth;
    int score;
    int flag;
    Move bestMove;
};

const int TT_SIZE = 1 << 20;          // must be a power of 2
std::vector<TTEntry> tt(TT_SIZE);

void clearTT() {
    std::fill(tt.begin(), tt.end(), TTEntry{ 0, 0, 0, EXACT, NO_MOVE });
}

// mate scores count plies from the root, the table needs them from this position
int scoreToTT(int score, int ply) {
    if (score > MATE_SCORE - 1000) return score + ply;
    if (score < -MATE_SCORE + 1000) return score - ply;
    return score;
}

int scoreFromTT(int score, int ply) {
    if (score > MATE_SCORE - 1000) return score - ply;
    if (score < -MATE_SCORE + 1000) return score + ply;
    return score;
}



//ACTUAL SEARCH PART

//Chcek for depth 0 and the position has no captures
int quiescence(Board& board, int alpha, int beta, int ply) {
    nodes++;
    checkTime();
    if (stopSearch) return 0;

    // the side to move doesn't have to capture, so the current eval is a floor
    int standPat = evaluate(board);
    if (standPat >= beta) return beta;
    if (standPat > alpha) alpha = standPat;

    if (ply >= 63) return alpha;     // killers has 64 slots

    MoveList currmoves;
    generateMoves(board, currmoves);

    int scores[256];
    for (int i = 0; i < currmoves.count; i++)
        scores[i] = scoreMove(board, currmoves.moves[i], ply);

    for (int i = 0; i < currmoves.count; i++) {
        pickBest(currmoves, scores, i);

        Move move = currmoves.moves[i];
        if (move.flag != CAPTURE && move.flag != EN_PASSANT)
            break;                   // captures come first, so the rest are quiet

        Board next = board;
        if (!makeMove(next, move)) continue;

        int score = -quiescence(next, -beta, -alpha, ply + 1);

        if (score >= beta) return beta;
        if (score > alpha) alpha = score;
    }
    return alpha;
}

int alphaBeta(Board& board, int depth, int alpha, int beta, int ply, bool allowNull) {
    nodes++;
    checkTime();
    if (stopSearch) return 0;
    if (useDraws && (board.halfmoveClock >= 100 || isRepetition(board))) return 0;
    if (ply >= 63) return evaluate(board);     // killers has 64 slots

    bool checked = inCheck(board);
    if (useCheckExtension && checked) depth++;

    if (depth == 0) return useQuiescence ? quiescence(board, alpha, beta, ply) : evaluate(board);

    TTEntry& entry = tt[board.hash & (TT_SIZE - 1)];
    Move ttMove = NO_MOVE;

    if (useTT && entry.key == board.hash) {
        ttMove = entry.bestMove;

        if (entry.depth >= depth) {
            int score = scoreFromTT(entry.score, ply);
            if (entry.flag == EXACT) return score;
            if (entry.flag == LOWER && score >= beta) return beta;
            if (entry.flag == UPPER && score <= alpha) return alpha;
        }
    }

    // skip my turn if i am still above beta
    if (useNullMove && allowNull && depth >= 3 && !checked && hasPieces(board)) {
        Board next = board;
        makeNullMove(next);

        history[historyCount++] = board.hash;
        int score = -alphaBeta(next, depth - 3, -beta, -beta + 1, ply + 1, false);
        historyCount--;

        if (stopSearch) return 0;
        if (score >= beta) return beta;
    }

    MoveList currmoves;
    generateMoves(board, currmoves);

    int scores[256];
    for (int i = 0; i < currmoves.count; i++)
        scores[i] = scoreMove(board, currmoves.moves[i], ply, ttMove);

    int legalmoves = 0;
    int alphaStart = alpha;
    Move bestMove = NO_MOVE;

    for (int i = 0; i < currmoves.count; i++) {
        if (useMoveOrdering) pickBest(currmoves, scores, i);

        Move move = currmoves.moves[i];
        Board next = board;
        if (!makeMove(next, move)) continue;
        legalmoves++;

        bool quiet = move.flag != CAPTURE && move.flag != EN_PASSANT && move.promotion == NO_PIECE;
        bool reduce = useLMR && legalmoves > 4 && depth >= 3 && quiet && !checked && !inCheck(next);
        history[historyCount++] = board.hash;

        // late quiet moves are usually bad, so only check if they beat alpha
        int score = alpha + 1;
        if (reduce)
            score = -alphaBeta(next, depth - 2, -alpha - 1, -alpha, ply + 1);

        if (score > alpha)
            score = -alphaBeta(next, depth - 1, -beta, -alpha, ply + 1);

        historyCount--;


        if (stopSearch) return 0;      // unfinished score

        if (score >= beta) {
            if (move.flag != CAPTURE && move.flag != EN_PASSANT)
                storeKiller(move, ply);
            if (useTT) entry = { board.hash, depth, scoreToTT(beta, ply), LOWER, move };
            return beta;
        }
        if (score > alpha) {
            alpha = score;
            bestMove = move;
        }
    }

    if (legalmoves == 0) {
        if (checked) return -MATE_SCORE + ply;
        return 0;
    }

    if (useTT) {
        int flag = (alpha > alphaStart) ? EXACT : UPPER;
        entry = { board.hash, depth, scoreToTT(alpha, ply), flag, bestMove };
    }
    return alpha;
}
 
Move findBestMove(Board& board, int depth, Move firstMove) {
    MoveList currmoves;
    generateMoves(board, currmoves);

    // last depth's best move goes first
    for (int i = 0; i < currmoves.count; i++) {
        if (sameMove(currmoves.moves[i], firstMove)) {
            std::swap(currmoves.moves[0], currmoves.moves[i]);
            break;
        }
    }

    Move bestMove = currmoves.moves[0];
    int alpha = -INFINITY_SCORE;
    int beta = INFINITY_SCORE;

    for (int i = 0; i < currmoves.count; i++) {

        Board next = board;
        if (!makeMove(next, currmoves.moves[i])) continue;

        history[historyCount++] = board.hash;
        int score = -alphaBeta(next, depth - 1, -beta, -alpha, 1);
        historyCount--;

        if (stopSearch) break;      // out of time: this score is unfinished

        if (score > alpha) {
            alpha = score;
            bestMove = currmoves.moves[i];
        }
    }

    rootScore = alpha;
    return bestMove;
}


Move think(Board& board, int timeMs, int maxDepth) {
    startTime = nowMs();
    stopSearch = false;
    nodes = 0;
    Move bestMove = NO_MOVE;

    for (int depth = 1; depth <= maxDepth; depth++) {
        currentDepth = depth;
        timeLimitMs = (depth == 1) ? 0 : timeMs;   // depth 1 always finishes so no illegal moves are made

        Move move = findBestMove(board, depth, bestMove);
        if (stopSearch)
            break;                                 // unfinished depth: keep the last one

        bestMove = move;
        std::cout << "info depth " << depth << " score cp " << rootScore << " nodes " << nodes
                  << " time " << nowMs() - startTime << " pv " << moveToString(bestMove) << std::endl;
      
        // the next depth takes longer than this one did
        if (useDraws && timeMs > 0 && nowMs() - startTime > timeMs / 2) break;
    }
    return bestMove;
}





// piece-square tables from PeSTO (Ronald Friederich), chessprogramming.org, CC BY-SA 3.0
// a8 is the first number, h1 is the last
const int mg_pawn_table[64] = {
      0,   0,   0,   0,   0,   0,  0,   0,
     98, 134,  61,  95,  68, 126, 34, -11,
     -6,   7,  26,  31,  65,  56, 25, -20,
    -14,  13,   6,  21,  23,  12, 17, -23,
    -27,  -2,  -5,  12,  17,   6, 10, -25,
    -26,  -4,  -4, -10,   3,   3, 33, -12,
    -35,  -1, -20, -23, -15,  24, 38, -22,
      0,   0,   0,   0,   0,   0,  0,   0,
};
const int eg_pawn_table[64] = {
      0,   0,   0,   0,   0,   0,   0,   0,
    178, 173, 158, 134, 147, 132, 165, 187,
     94, 100,  85,  67,  56,  53,  82,  84,
     32,  24,  13,   5,  -2,   4,  17,  17,
     13,   9,  -3,  -7,  -7,  -8,   3,  -1,
      4,   7,  -6,   1,   0,  -5,  -1,  -8,
     13,   8,   8,  10,  13,   0,   2,  -7,
      0,   0,   0,   0,   0,   0,   0,   0,
};
const int mg_knight_table[64] = {
    -167, -89, -34, -49,  61, -97, -15, -107,
     -73, -41,  72,  36,  23,  62,   7,  -17,
     -47,  60,  37,  65,  84, 129,  73,   44,
      -9,  17,  19,  53,  37,  69,  18,   22,
     -13,   4,  16,  13,  28,  19,  21,   -8,
     -23,  -9,  12,  10,  19,  17,  25,  -16,
     -29, -53, -12,  -3,  -1,  18, -14,  -19,
    -105, -21, -58, -33, -17, -28, -19,  -23,
};
const int eg_knight_table[64] = {
    -58, -38, -13, -28, -31, -27, -63, -99,
    -25,  -8, -25,  -2,  -9, -25, -24, -52,
    -24, -20,  10,   9,  -1,  -9, -19, -41,
    -17,   3,  22,  22,  22,  11,   8, -18,
    -18,  -6,  16,  25,  16,  17,   4, -18,
    -23,  -3,  -1,  15,  10,  -3, -20, -22,
    -42, -20, -10,  -5,  -2, -20, -23, -44,
    -29, -51, -23, -15, -22, -18, -50, -64,
};
const int mg_bishop_table[64] = {
    -29,   4, -82, -37, -25, -42,   7,  -8,
    -26,  16, -18, -13,  30,  59,  18, -47,
    -16,  37,  43,  40,  35,  50,  37,  -2,
     -4,   5,  19,  50,  37,  37,   7,  -2,
     -6,  13,  13,  26,  34,  12,  10,   4,
      0,  15,  15,  15,  14,  27,  18,  10,
      4,  15,  16,   0,   7,  21,  33,   1,
    -33,  -3, -14, -21, -13, -12, -39, -21,
};
const int eg_bishop_table[64] = {
    -14, -21, -11,  -8,  -7,  -9, -17, -24,
     -8,  -4,   7, -12,  -3, -13,  -4, -14,
      2,  -8,   0,  -1,  -2,   6,   0,   4,
     -3,   9,  12,   9,  14,  10,   3,   2,
     -6,   3,  13,  19,   7,  10,  -3,  -9,
    -12,  -3,   8,  10,  13,   3,  -7, -15,
    -14, -18,  -7,  -1,   4,  -9, -15, -27,
    -23,  -9, -23,  -5,  -9, -16,  -5, -17,
};
const int mg_rook_table[64] = {
     32,  42,  32,  51,  63,   9,  31,  43,
     27,  32,  58,  62,  80,  67,  26,  44,
     -5,  19,  26,  36,  17,  45,  61,  16,
    -24, -11,   7,  26,  24,  35,  -8, -20,
    -36, -26, -12,  -1,   9,  -7,   6, -23,
    -45, -25, -16, -17,   3,   0,  -5, -33,
    -44, -16, -20,  -9,  -1,  11,  -6, -71,
    -19, -13,   1,  17,  16,   7, -37, -26,
};
const int eg_rook_table[64] = {
     13,  10,  18,  15,  12,  12,   8,   5,
     11,  13,  13,  11,  -3,   3,   8,   3,
      7,   7,   7,   5,   4,  -3,  -5,  -3,
      4,   3,  13,   1,   2,   1,  -1,   2,
      3,   5,   8,   4,  -5,  -6,  -8, -11,
     -4,   0,  -5,  -1,  -7, -12,  -8, -16,
     -6,  -6,   0,   2,  -9,  -9, -11,  -3,
     -9,   2,   3,  -1,  -5, -13,   4, -20,
};
const int mg_queen_table[64] = {
    -28,   0,  29,  12,  59,  44,  43,  45,
    -24, -39,  -5,   1, -16,  57,  28,  54,
    -13, -17,   7,   8,  29,  56,  47,  57,
    -27, -27, -16, -16,  -1,  17,  -2,   1,
     -9, -26,  -9, -10,  -2,  -4,   3,  -3,
    -14,   2, -11,  -2,  -5,   2,  14,   5,
    -35,  -8,  11,   2,   8,  15,  -3,   1,
     -1, -18,  -9,  10, -15, -25, -31, -50,
};
const int eg_queen_table[64] = {
     -9,  22,  22,  27,  27,  19,  10,  20,
    -17,  20,  32,  41,  58,  25,  30,   0,
    -20,   6,   9,  49,  47,  35,  19,   9,
      3,  22,  24,  45,  57,  40,  57,  36,
    -18,  28,  19,  47,  31,  34,  39,  23,
    -16, -27,  15,   6,   9,  17,  10,   5,
    -22, -23, -30, -16, -16, -23, -36, -32,
    -33, -28, -22, -43,  -5, -32, -20, -41,
};
const int mg_king_table[64] = {
    -65,  23,  16, -15, -56, -34,   2,  13,
     29,  -1, -20,  -7,  -8,  -4, -38, -29,
     -9,  24,   2, -16, -20,   6,  22, -22,
    -17, -20, -12, -27, -30, -25, -14, -36,
    -49,  -1, -27, -39, -46, -44, -33, -51,
    -14, -14, -22, -46, -44, -30, -15, -27,
      1,   7,  -8, -64, -43, -16,   9,   8,
    -15,  36,  12, -54,   8, -28,  24,  14,
};
const int eg_king_table[64] = {
    -74, -35, -18, -18, -11,  15,   4, -17,
    -12,  17,  14,  17,  17,  38,  23,  11,
     10,  17,  23,  15,  20,  45,  44,  13,
     -8,  22,  24,  27,  26,  33,  26,   3,
    -18,  -4,  21,  24,  27,  23,   9, -11,
    -19,  -3,  11,  21,  23,  16,   7,  -9,
    -27, -11,   4,  13,  14,   4,  -5, -17,
    -53, -34, -21, -11, -28, -14, -24, -43,
};

const int* MG_TABLE[6] = { mg_pawn_table, mg_knight_table, mg_bishop_table, mg_rook_table, mg_queen_table, mg_king_table };
const int* EG_TABLE[6] = { eg_pawn_table, eg_knight_table, eg_bishop_table, eg_rook_table, eg_queen_table, eg_king_table };

const int MG_VALUE[6] = { 82, 337, 365, 477, 1025, 0 };
const int EG_VALUE[6] = { 94, 281, 297, 512, 936, 0 };
const int PHASE_INC[6] = { 0, 1, 1, 2, 4, 0 };       // 24 with every piece on the board

bool usePesto = true;


bool usePassed = true;

const int MG_PASSED[8] = { 0, 0, 5, 10, 20, 40, 60, 0 };        // by how far the pawn has gone
const int EG_PASSED[8] = { 0, 10, 15, 30, 50, 80, 130, 0 };

// no enemy pawn in front of it on its own file or the two next to it
bool isPassed(int square, int color, U64 enemyPawns) {
    const U64 FILE_A = 0x0101010101010101ULL;
    int file = square % 8;
    int rank = square / 8;

    U64 files = FILE_A << file;
    if (file > 0) files |= FILE_A << (file - 1);
    if (file < 7) files |= FILE_A << (file + 1);

    U64 ahead = (color == WHITE) ? ~0ULL << (8 * (rank + 1)) : (1ULL << (8 * rank)) - 1;
    return (files & ahead & enemyPawns) == 0;
}



int evaluate(const Board& board) {
    if (!usePesto) return evaluateMaterial(board);

    int mg[2] = { 0, 0 };
    int eg[2] = { 0, 0 };
    int phase = 0;

    for (int piece = 0; piece < 12; piece++) {
        int type = piece % 6;
        int color = (piece < 6) ? WHITE : BLACK;

        U64 pieces = board.pieces[piece];
        while (pieces) {
            int square = popLowest(pieces);
            int index = (color == WHITE) ? square ^ 56 : square;    // the tables start at a8, not a1

            mg[color] += MG_VALUE[type] + MG_TABLE[type][index];
            eg[color] += EG_VALUE[type] + EG_TABLE[type][index];
            phase += PHASE_INC[type];


            if (usePassed && type == 0 && isPassed(square, color, board.pieces[(color == WHITE) ? BP : WP])) {
                int rank = (color == WHITE) ? square / 8 : 7 - square / 8;
                mg[color] += MG_PASSED[rank];
                eg[color] += EG_PASSED[rank];
            }
        }
    }
    if (phase > 24) phase = 24;      // early promotions

    int us = board.side;
    int them = (us == WHITE) ? BLACK : WHITE;
    int mgScore = mg[us] - mg[them];
    int egScore = eg[us] - eg[them];

    return (mgScore * phase + egScore * (24 - phase)) / 24;
}