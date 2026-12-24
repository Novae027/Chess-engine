#include "search.h"
#include <iostream>
#include <chrono>

long long startTime = 0;
int timeLimitMs = 0;          // 0 = no limit
bool stopSearch = false;
        
int rootScore = 0;    // score of the last finished root search
int currentDepth = 0;

bool useNullMove = true;
bool useLMR = true;
bool useCheckExtension = true;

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

int evaluate(const Board& board) {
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

        int score = -alphaBeta(next, depth - 3, -beta, -beta + 1, ply + 1, false);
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

        // late quiet moves are usually bad, so only check if they beat alpha
        int score = alpha + 1;
        if (reduce)
            score = -alphaBeta(next, depth - 2, -alpha - 1, -alpha, ply + 1);

        if (score > alpha)
            score = -alphaBeta(next, depth - 1, -beta, -alpha, ply + 1);
        if (stopSearch) return 0;      // unfinished score, don't store it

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

        int score = -alphaBeta(next, depth - 1, -beta, -alpha, 1);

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
    }
    return bestMove;
}