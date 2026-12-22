#pragma once
#include <cstdint>
#include <bit>
#include <string>

using U64 = uint64_t;
enum Color { WHITE, BLACK };
enum Piece { WP, WN, WB, WR, WQ, WK, BP, BN, BB, BR, BQ, BK, NO_PIECE };

extern bool useTT;
void clearTT();//clears the transposition table

//not used now(after magicboards)
//const U64 NOT_A_FILE  = ~0x0101010101010101ULL;
//const U64 NOT_H_FILE  = ~0x8080808080808080ULL;
//const U64 NOT_AB_FILE = NOT_A_FILE & (NOT_A_FILE << 1);
//const U64 NOT_GH_FILE = NOT_H_FILE & (NOT_H_FILE >> 1);




// a1 = 0, b1 = 1 ... h1 = 7, a2 = 8 ... h8 = 63
int squareOf(int rank, int file);           // rank 0-7, file 0-7
U64 bit(int square);                        // bitboard with only this square set
bool isSet(U64 bb, int square);             // is this square set?
int countBits(U64 bb);                      // how many squares are set
int popLowest(U64& bb);                     // remove lowest set square, return it
int squareFromName(const std::string& name);   // "e4" -> 28
std::string nameOfSquare(int square);          // 28 -> "e4"


enum MoveFlag { QUIET, CAPTURE, DOUBLE_PUSH, EN_PASSANT, CASTLING };

struct Move {
    int from;
    int to;
    int piece;        // which piece moves
    int promotion;    // piece it becomes, or NO_PIECE
    int flag;         // QUIET, CAPTURE, DOUBLE_PUSH, EN_PASSANT, CASTLING
};

struct MoveList {
    Move moves[256];
    int count = 0;

    void add(int from, int to, int piece, int promotion, int flag) {
        moves[count] = { from, to, piece, promotion, flag };
        count++;
    }
};