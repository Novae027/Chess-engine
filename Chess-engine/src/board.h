#pragma once
#include "types.h"

struct Board {
    U64 pieces[12];     // one bitboard per piece type { WP, WN, WB, WR, WQ, WK, BP, BN, BB, BR, BQ, BK } ;
    U64 occupied[3];    // [WHITE], [BLACK], [2] = both colours
    U64 hash;           // Zobrist key of this position
    Color side;         // whose turn
    int enPassant;      // en passant square, -1 if none
    int castling;       // white king side = 1, white queen side = 2, black king side = 4, black queen side = 8
    int halfmoveClock;
    int fullmoveNumber;

};


extern U64 knightAttacks[64], kingAttacks[64], pawnAttacks[2][64];

void printBitboard(U64 bb);//print a bb
void initLeaperTables();//attack squares

void loadFEN(Board& board, const std::string& fen);//fen->board
void printBoard(const Board& board);//print the full board

U64 slowRookAttacks(int square, U64 blockers);
U64 slowBishopAttacks(int square, U64 blockers);
U64 random64();

extern U64 rookMask[64];
extern U64 bishopMask[64];
extern U64 pieceKeys[12][64];
extern U64 sideKey;
extern U64 castlingKeys[16];
extern U64 enPassantKeys[64];

void initZobrist();
U64 computeHash(const Board& board);

void initMagics();
U64 rookAttacks(int square, U64 occupied);
U64 bishopAttacks(int square, U64 occupied);
U64 queenAttacks(int square, U64 occupied);


std::string moveToString(const Move& move);
void printMoves(const MoveList& list);

bool isSquareAttacked(const Board& board, int square, Color byColor);
void generateMoves(const Board& board, MoveList& list);
void generatePieceMoves(const Board& board, MoveList& list);

bool makeMove(Board& board, const Move& move);
long long perft(const Board& board, int depth);
void perftDivide(const Board& board, int depth);
int pieceOccupation(Board& board, int square);