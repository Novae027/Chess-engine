#include "search.h"
#include <iostream>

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
//not used just for checking
int minimax(Board& board, int depth, int ply) {
    nodes++;
    if (depth == 0)return evaluate(board);

    MoveList currmoves;

    generateMoves(board, currmoves);
    int bestscore = -INFINITY_SCORE;
    int legalmoves = 0;
    int score = 0;
    for (int i = 0; i < currmoves.count; i++) {

        Board saved = board;
        if (!makeMove(board, currmoves.moves[i]))continue;
        legalmoves++;

        score = -minimax(board, depth - 1, ply + 1);
        board = saved;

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
        Board saved = board;
        if (!makeMove(board, currmoves.moves[i])) continue;

        int score = -minimax(board, depth - 1, 1);
        board = saved;

        if (score > bestScore) {
            bestScore = score;
            bestMove = currmoves.moves[i];
        }
    }

    return bestMove;
}



int alphaBeta(Board& board, int depth, int alpha, int beta, int ply) {
    nodes++;
    if (depth == 0)return evaluate(board);
    
    MoveList currmoves;
    generateMoves(board, currmoves);

    int bestscore = -INFINITY_SCORE;
    int legalmoves = 0;

    for (int i = 0; i < currmoves.count; i++) {
        Board saved = board;
        if (!makeMove(board, currmoves.moves[i]))continue;
        legalmoves++;


        int score = -alphaBeta(board, depth - 1, -beta, -alpha, ply + 1);

        board = saved;

        if (score >= beta) return beta; 

        if (score > bestscore) {
            bestscore = score;
        }
        if (score > alpha) {
            alpha = score;
        }
        if (score < beta) {
            beta = score;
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
Move findBestMove(Board& board, int depth) {
    MoveList currmoves;
    generateMoves(board, currmoves);

    Move bestMove = currmoves.moves[0];
    int alpha = -INFINITY_SCORE;
    int beta = INFINITY_SCORE;

    for (int i = 0; i < currmoves.count; i++) {
        Board saved = board;
        if (!makeMove(board, currmoves.moves[i])) continue;

        int score = -alphaBeta(board, depth - 1, -beta, -alpha, 1);
        board = saved;

        if (score > alpha) {
            alpha = score;
            bestMove = currmoves.moves[i];
        }
    }

    return bestMove;
}
