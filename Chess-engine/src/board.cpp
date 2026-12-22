#include "board.h"
#include <iostream>
#include <sstream>

const std::string PIECE_LETTERS = "PNBRQKpnbrqk";

//helpers

int squareOf(int rank, int file) {
    return rank * 8 + file;
}

U64 bit(int square) {
    return 1ULL << square;
}

bool isSet(U64 bb, int square) {
    return (bb >> square) & 1;
}

int countBits(U64 bb) {
    return std::popcount(bb);
}

int popLowest(U64& bb) {
    int square = std::countr_zero(bb);
    bb = bb & (bb - 1);
    return square;
}

int squareFromName(const std::string& name) {
    int file = name[0] - 'a';
    int rank = name[1] - '1';
    return squareOf(rank, file);
}

std::string nameOfSquare(int square) {
    std::string name;
    name += char('a' + square % 8);
    name += char('1' + square / 8);
    return name;
}

//printing part

void printBitboard(U64 bb) {
    for (int rank = 7; rank >= 0; rank--) {
        std::cout << rank + 1 << "  ";

        for (int file = 0; file < 8; file++) {
            if (isSet(bb, squareOf(rank, file)))
                std::cout << "1 ";
            else
                std::cout << ". ";
        }
        std::cout << "\n";
    }
    std::cout << "   a b c d e f g h\n\n";
}
void printBoard(const Board& board) {
    for (int rank = 7; rank >= 0; rank--) {
        std::cout << rank + 1 << "  ";

        for (int file = 0; file < 8; file++) {
            char letter = '.';
            for (int piece = 0; piece < 12; piece++) {
                if (isSet(board.pieces[piece], squareOf(rank, file)))
                    letter = PIECE_LETTERS[piece];
            }
            std::cout << letter << ' ';
        }
        std::cout << "\n";
    }

    std::cout << "   a b c d e f g h\n";
    std::cout << "side to move: " << (board.side == WHITE ? "white" : "black") << "\n";
    std::cout << "castling: " << board.castling << "\n";
    std::cout << "en passant: " << (board.enPassant == -1 ? "-" : nameOfSquare(board.enPassant)) << "\n\n";
}

// e2e4, or e7e8q for a promotion
std::string moveToString(const Move& move) {
    std::string text = nameOfSquare(move.from) + nameOfSquare(move.to);

    if (move.promotion != NO_PIECE) {
        const std::string promotionLetters = "nbrq";
        int index = (move.promotion % 6) - 1;      // knight=0, bishop=1, rook=2, queen=3
        text += promotionLetters[index];
    }
    return text;
}
void printMoves(const MoveList& list) {
    for (int i = 0; i < list.count; i++)
        std::cout << moveToString(list.moves[i]) << " ";
    std::cout << "\n" << list.count << " moves\n\n";
}

U64 pieceKeys[12][64];
U64 sideKey;
U64 castlingKeys[16];
U64 enPassantKeys[64];

// one random number for every fact about a position
void initZobrist() {
    for (int piece = 0; piece < 12; piece++)
        for (int square = 0; square < 64; square++)
            pieceKeys[piece][square] = random64();

    sideKey = random64();
    for (int i = 0; i < 16; i++) castlingKeys[i] = random64();
    for (int i = 0; i < 64; i++) enPassantKeys[i] = random64();
}

// used by FEN and makeMove 
U64 computeHash(const Board& board) {
    U64 hash = 0;
    for (int piece = 0; piece < 12; piece++) {
        U64 bb = board.pieces[piece];
        while (bb) hash ^= pieceKeys[piece][popLowest(bb)];
    }
    if (board.side == BLACK) hash ^= sideKey;
    hash ^= castlingKeys[board.castling];
    if (board.enPassant != -1) hash ^= enPassantKeys[board.enPassant];
    return hash;
}

//FEN
void loadFEN(Board& board, const std::string& fen) {
    board = Board{};  

    std::istringstream input(fen);
    std::string placement, side, castling, enPassant;
    input >> placement >> side >> castling >> enPassant >> board.halfmoveClock >> board.fullmoveNumber;


    int rank = 7;
    int file = 0;
    for (char c : placement) {
        if (c == '/') {
            rank--;
            file = 0;
        }
        else if (c >= '1' && c <= '8') {
            file += c - '0';           
        }
        else {
            int piece = PIECE_LETTERS.find(c);
            board.pieces[piece] |= bit(squareOf(rank, file));
            file++;
        }
    }

   
    for (int piece = WP; piece <= WK; piece++) board.occupied[WHITE] |= board.pieces[piece];
    for (int piece = BP; piece <= BK; piece++) board.occupied[BLACK] |= board.pieces[piece];
    board.occupied[2] = board.occupied[WHITE] | board.occupied[BLACK];


    board.side = (side == "w") ? WHITE : BLACK;

    board.castling = 0;
    if (castling.find('K') != std::string::npos) board.castling |= 1;
    if (castling.find('Q') != std::string::npos) board.castling |= 2;
    if (castling.find('k') != std::string::npos) board.castling |= 4;
    if (castling.find('q') != std::string::npos) board.castling |= 8;

    board.enPassant = (enPassant == "-") ? -1 : squareFromName(enPassant);
    board.hash = computeHash(board);
}


//Magic Bitboards

U64 knightAttacks[64];
U64 kingAttacks[64];
U64 pawnAttacks[2][64];

U64 rookMask[64];      // squares that can block a rook here (no edges, no own square)
U64 bishopMask[64];    // squares that can block a bishop here (no edges, no own square)

U64 rookMagic[64];      //magic number(u64) for each square for rook
U64 bishopMagic[64];    //magic number(u64) for each square for bishop

int rookShift[64];     // 64 - countBits(rookMask[sq])
int bishopShift[64];   // 64 - countBits(bishopMask[sq])

U64 rookTable[64][4096];
U64 bishopTable[64][512];

U64 getRookMask(int square) {
    U64 mask = 0;
    int rank = square / 8;
    int file = square % 8;

    for (int r = rank + 1; r <= 6; r++) mask |= (1ULL << (r * 8 + file)); // Up (stops at r=6)
    for (int r = rank - 1; r >= 1; r--) mask |= (1ULL << (r * 8 + file)); // Down (stops at r=1)
    for (int f = file + 1; f <= 6; f++) mask |= (1ULL << (rank * 8 + f)); // Right (stops at f=6)
    for (int f = file - 1; f >= 1; f--) mask |= (1ULL << (rank * 8 + f)); // Left (stops at f=1)

    return mask;
}

U64 getBishopMask(int square) {
    U64 mask = 0;
    int rank = square / 8;
    int file = square % 8;

    
    for (int r = rank + 1, f = file + 1; r <= 6 && f <= 6; r++, f++) mask |= (1ULL << (r * 8 + f));
    for (int r = rank + 1, f = file - 1; r <= 6 && f >= 1; r++, f--) mask |= (1ULL << (r * 8 + f));
    for (int r = rank - 1, f = file + 1; r >= 1 && f <= 6; r--, f++) mask |= (1ULL << (r * 8 + f));
    for (int r = rank - 1, f = file - 1; r >= 1 && f >= 1; r--, f--) mask |= (1ULL << (r * 8 + f));

    return mask;
}

static void initRookSquare(int square) {

    U64 mask = rookMask[square];
    int shift = rookShift[square];

    while (true) {

        U64 candidatemagic = random64() & random64() & random64();
        U64 temptable[4096] = { 0 };

        bool passed = true;

        U64 pattern = 0;

        do{
            U64 correctbb = slowRookAttacks(square, pattern);

            int check = (candidatemagic * pattern) >> shift;

            if (temptable[check] != 0 && temptable[check] != correctbb) {
                passed = false;
                break;
            }

            temptable[check] = correctbb;
            pattern = (pattern - mask) & mask;

        } while (pattern != 0);


        if (passed) {

            rookMagic[square] = candidatemagic;

            for (int i = 0; i < 4096; i++) {
                rookTable[square][i] = temptable[i];
            }
            break;
        }

    }

}
static void initBishopSquare(int square) {
    
    U64 mask = bishopMask[square];

    int shift = bishopShift[square];

    while (true) {

        U64 candidatemagic = random64() & random64() & random64();

        U64 pattern = 0;

        U64 temptable[512] = { 0 };

        bool passed = true;

        do {
            U64 correctbb = slowBishopAttacks(square, pattern);

            int check = (candidatemagic * pattern) >> shift;

            if (temptable[check] != 0 && temptable[check] != correctbb) {
                passed = false;
                break;
            }

            temptable[check] = correctbb;
            pattern = (pattern - mask) & mask;


            
        } while (pattern != 0);

        if (passed) {
            bishopMagic[square] = candidatemagic;

            for (int i = 0; i < 512; i++) {
                bishopTable[square][i] = temptable[i];
            }
            break;
        }

    }
}

void initMagics() {
    for (int square = 0; square < 64; square++) {
        rookMask[square] = getRookMask(square);
        bishopMask[square] = getBishopMask(square);

        rookShift[square]   = 64 - countBits(rookMask[square]);
        bishopShift[square] = 64 - countBits(bishopMask[square]);
    }

    for (int i = 0; i < 64; i++) {
        initRookSquare(i);
        initBishopSquare(i);
    }
}



U64 rookAttacks(int square, U64 occupied) {

    U64 blockers = occupied & rookMask[square];

    U64 key = (blockers * rookMagic[square]) >> rookShift[square];

    return rookTable[square][key];
}
U64 bishopAttacks(int square, U64 occupied) {

    U64 blockers = occupied & bishopMask[square];

    U64 key = (blockers * bishopMagic[square]) >> bishopShift[square];

    return bishopTable[square][key];

}
U64 queenAttacks(int square, U64 occupied) {
    return rookAttacks(square, occupied) | bishopAttacks(square, occupied);
}




void addIfOnBoard(U64& b, int rank, int file) {
    if (rank >= 0 && rank < 8 && file >= 0 && file < 8)
        b = b | bit(squareOf(rank, file));
}

void initLeaperTables() {
    int knightRank[] = { 2, 1, -1, -2, -2, -1, 1, 2 };
    int knightFile[] = { 1, 2, 2, 1, -1, -2, -2, -1 };

    int kingRank[] = { 1, 1, 1, 0, 0, -1, -1, -1 };
    int kingFile[] = { -1, 0, 1, -1, 1, -1, 0, 1 };

    for (int square = 0; square < 64; square++) {
        int rank = square / 8;
        int file = square % 8;

        U64 knight = 0;
        U64 king = 0;
        for (int i = 0; i < 8; i++) {
            addIfOnBoard(knight, rank + knightRank[i], file + knightFile[i]);
            addIfOnBoard(king,   rank + kingRank[i],   file + kingFile[i]);
        }

        //pawns 
        U64 whitePawn = 0;
        addIfOnBoard(whitePawn, rank + 1, file - 1);
        addIfOnBoard(whitePawn, rank + 1, file + 1);

        U64 blackPawn = 0;
        addIfOnBoard(blackPawn, rank - 1, file - 1);
        addIfOnBoard(blackPawn, rank - 1, file + 1);

        knightAttacks[square] = knight;
        kingAttacks[square] = king;
        pawnAttacks[WHITE][square] = whitePawn;
        pawnAttacks[BLACK][square] = blackPawn;
    }
}



bool isSquareAttacked(const Board& board, int square, Color byColor) {



    int offset = 0;
    if (byColor == BLACK)offset = 6;

    Color oppcolor = (byColor == WHITE) ? BLACK : WHITE;
    //pawns
    if (pawnAttacks[oppcolor][square] & board.pieces[WP + offset])return true;


    //knight and kings
    if (knightAttacks[square] & board.pieces[WN + offset]) return true;
    if (kingAttacks[square]   & board.pieces[WK + offset]) return true;

    //Bishops & Queens (diagonal sliders)
    U64 diagAttackers = board.pieces[WB + offset] | board.pieces[WQ + offset];
    if (bishopAttacks(square, board.occupied[2]) & diagAttackers) return true;

    //Rooks & Queens (straight sliders)
    U64 straightAttackers = board.pieces[WR + offset] | board.pieces[WQ + offset];
    if (rookAttacks(square, board.occupied[2]) & straightAttackers) return true;
    
    return false;

}




//MOVE GENERATION


// Adds a pawn move. On the last rank it adds 4 moves, one per promotion piece.
void addPawnMove(MoveList& list, int from, int to, int pawn, int flag, Color side) {
    int lastRank = (side == WHITE) ? 7 : 0;
    int offset   = (side == WHITE) ? 0 : 6;

    if (to / 8 == lastRank) {
        list.add(from, to, pawn, WQ + offset, flag);
        list.add(from, to, pawn, WR + offset, flag);
        list.add(from, to, pawn, WB + offset, flag);
        list.add(from, to, pawn, WN + offset, flag);
    }
    else {
        list.add(from, to, pawn, NO_PIECE, flag);
    }
}

void generatePawnMoves(const Board& board, MoveList& list) {
    Color side  = board.side;
    Color enemy = (side == WHITE) ? BLACK : WHITE;
    int pawn      = (side == WHITE) ? WP : BP;
    int up        = (side == WHITE) ? 8 : -8;
    int startRank = (side == WHITE) ? 1 : 6;

    U64 occupied = board.occupied[2];
    U64 pawns = board.pieces[pawn];

    while (pawns) {
        int from = popLowest(pawns);

        // one step forward (and two from the start rank)
        int to = from + up;
        if (!isSet(occupied, to)) {
            addPawnMove(list, from, to, pawn, QUIET, side);

            int twoSteps = to + up;
            if (from / 8 == startRank && !isSet(occupied, twoSteps))
                list.add(from, twoSteps, pawn, NO_PIECE, DOUBLE_PUSH);
        }

        // captures
        U64 captures = pawnAttacks[side][from] & board.occupied[enemy];
        while (captures) {
            int target = popLowest(captures);
            addPawnMove(list, from, target, pawn, CAPTURE, side);
        }

        // en passant
        if (board.enPassant != -1 && isSet(pawnAttacks[side][from], board.enPassant))
            list.add(from, board.enPassant, pawn, NO_PIECE, EN_PASSANT);
    }
}

//Basically where can a piece go from a square  (ignoring own pieces for now)
U64 attacksOf(int pieceType, int square, U64 occupied) {
    if (pieceType == WN) return knightAttacks[square];
    if (pieceType == WB) return bishopAttacks(square, occupied);
    if (pieceType == WR) return rookAttacks(square, occupied);
    if (pieceType == WQ) return queenAttacks(square, occupied);
    return kingAttacks[square];   // WK
}

void generatePieceMoves(const Board& board, MoveList& list) {
    Color side  = board.side;
    Color enemy = (side == WHITE) ? BLACK : WHITE;
    int offset  = (side == WHITE) ? 0 : 6;


    for (int pieceType = WN; pieceType <= WK; pieceType++) {
        int piece = pieceType + offset;
        U64 pieces = board.pieces[piece];



        while (pieces) {

            int from = popLowest(pieces);

            U64 targets = attacksOf(pieceType, from, board.occupied[2]) & ~board.occupied[side];


            while (targets) {
                int to = popLowest(targets);
                int flag = isSet(board.occupied[enemy], to) ? CAPTURE : QUIET;

                list.add(from, to, piece, NO_PIECE, flag);


            }
        }
    }
}

// Castling: right still there, squares between empty,
// king not in check and not passing through an attacked square.
// (Landing in check is caught later by makeMove.)
void generateCastling(const Board& board, MoveList& list) {
    U64 occupied = board.occupied[2];

    if (board.side == WHITE) {
        bool kingSafe = !isSquareAttacked(board, squareFromName("e1"), BLACK);

        if ((board.castling & 1) && kingSafe
            && !isSet(occupied, squareFromName("f1")) && !isSet(occupied, squareFromName("g1"))
            && !isSquareAttacked(board, squareFromName("f1"), BLACK))
            list.add(squareFromName("e1"), squareFromName("g1"), WK, NO_PIECE, CASTLING);

        if ((board.castling & 2) && kingSafe
            && !isSet(occupied, squareFromName("d1")) && !isSet(occupied, squareFromName("c1"))
            && !isSet(occupied, squareFromName("b1"))
            && !isSquareAttacked(board, squareFromName("d1"), BLACK))
            list.add(squareFromName("e1"), squareFromName("c1"), WK, NO_PIECE, CASTLING);
    }
    else {
        bool kingSafe = !isSquareAttacked(board, squareFromName("e8"), WHITE);

        if ((board.castling & 4) && kingSafe
            && !isSet(occupied, squareFromName("f8")) && !isSet(occupied, squareFromName("g8"))
            && !isSquareAttacked(board, squareFromName("f8"), WHITE))
            list.add(squareFromName("e8"), squareFromName("g8"), BK, NO_PIECE, CASTLING);

        if ((board.castling & 8) && kingSafe
            && !isSet(occupied, squareFromName("d8")) && !isSet(occupied, squareFromName("c8"))
            && !isSet(occupied, squareFromName("b8"))
            && !isSquareAttacked(board, squareFromName("d8"), WHITE))
            list.add(squareFromName("e8"), squareFromName("c8"), BK, NO_PIECE, CASTLING);
    }
}

void generateMoves(const Board& board, MoveList& list) {
    generatePawnMoves(board, list);
    generatePieceMoves(board, list);
    generateCastling(board, list);
}

// Castling rights left after a move touches a square.
// Moving the king or a rook (or capturing a rook) removes the right.
const int CASTLING_KEEP[64] = {
    13, 15, 15, 15, 12, 15, 15, 14,     // a1 rook, e1 king, h1 rook
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15,
     7, 15, 15, 15,  3, 15, 15, 11      // a8 rook, e8 king, h8 rook
};


int pieceOccupation(Board& board, int square) {

    for (int i = 0; i < 12; i++) {
        if (isSet(board.pieces[i], square)) {
            return i;
        }
    }
    return NO_PIECE;
}

//returns false if that move is not illegal and make the move and changes the hash key
bool makeMove(Board& board, const Move& move) {
    Color side = board.side;
    Color enemy = (side == WHITE) ? BLACK : WHITE;

    if (move.flag == CAPTURE) {

        int sq = move.to;
        int piece = pieceOccupation(board, sq);

        board.pieces[piece] &= ~bit(sq);
        board.hash ^= pieceKeys[piece][sq];
    }
    else if (move.flag == EN_PASSANT) {

        int sq = (side == WHITE) ? move.to - 8 : move.to + 8;   // pawn is behind the target square
        int pawn = (side == WHITE) ? BP : WP;

        board.pieces[pawn] &= ~bit(sq);
        board.hash ^= pieceKeys[pawn][sq];
    }
    else if (move.flag == CASTLING) {

        int rook = (side == WHITE) ? WR : BR;
        int rookFrom, rookTo;

        if (move.to == squareFromName("g1"))      { rookFrom = squareFromName("h1"); rookTo = squareFromName("f1"); }
        else if (move.to == squareFromName("c1")) { rookFrom = squareFromName("a1"); rookTo = squareFromName("d1"); }
        else if (move.to == squareFromName("g8")) { rookFrom = squareFromName("h8"); rookTo = squareFromName("f8"); }
        else                                      { rookFrom = squareFromName("a8"); rookTo = squareFromName("d8"); }

        board.pieces[rook] &= ~bit(rookFrom);
        board.pieces[rook] |= bit(rookTo);
        board.hash ^= pieceKeys[rook][rookFrom] ^ pieceKeys[rook][rookTo];
    }

    board.pieces[move.piece] &= ~bit(move.from);
    board.hash ^= pieceKeys[move.piece][move.from];

    if (move.promotion != NO_PIECE) {
        board.pieces[move.promotion] |= bit(move.to);
        board.hash ^= pieceKeys[move.promotion][move.to];
    }
    else {
        board.pieces[move.piece] |= bit(move.to);
        board.hash ^= pieceKeys[move.piece][move.to];
    }

    if (board.enPassant != -1) board.hash ^= enPassantKeys[board.enPassant];   // remove old hash key then add it again 

    if (move.flag == DOUBLE_PUSH) {
        board.enPassant = (move.from + move.to) / 2;
    }
    else {
        board.enPassant = -1;
    }
    if (board.enPassant != -1) board.hash ^= enPassantKeys[board.enPassant];   // add new

    board.hash ^= castlingKeys[board.castling];
    board.castling &= CASTLING_KEEP[move.from] & CASTLING_KEEP[move.to];
    board.hash ^= castlingKeys[board.castling];

    if (move.piece == WP || move.piece == BP || move.flag == CAPTURE || move.flag == EN_PASSANT) {
        board.halfmoveClock = 0;
    }
    else {
        board.halfmoveClock++;
    }

    if (side == BLACK) {
        board.fullmoveNumber++;
    }

    board.occupied[WHITE] = 0;
    board.occupied[BLACK] = 0;
    for (int piece = WP; piece <= WK; piece++) board.occupied[WHITE] |= board.pieces[piece];
    for (int piece = BP; piece <= BK; piece++) board.occupied[BLACK] |= board.pieces[piece];
    board.occupied[2] = board.occupied[WHITE] | board.occupied[BLACK];

    board.side = enemy;
    board.hash ^= sideKey;

    U64 king = board.pieces[(side == WHITE) ? WK : BK];
    int kingSquare = popLowest(king);

    if (isSquareAttacked(board, kingSquare, enemy)) {   // left our own king in check
        return false;
    }
    return true;
}


// Count every position reachable in depth moves
long long perft(const Board& board, int depth) {
    if (depth == 0)
        return 1;

    MoveList list;
    generateMoves(board, list);

    long long total = 0;
    for (int i = 0; i < list.count; i++) {
        Board next = board;
        if (makeMove(next, list.moves[i]))
            total += perft(next, depth - 1);
    }
    return total;
}

// Same, but prints the count after each first move. Use it to find bugs.
void perftDivide(const Board& board, int depth) {
    MoveList list;
    generateMoves(board, list);

    long long total = 0;
    for (int i = 0; i < list.count; i++) {
        Board next = board;
        if (!makeMove(next, list.moves[i]))
            continue;

        long long count = perft(next, depth - 1);
        std::cout << moveToString(list.moves[i]) << ": " << count << "\n";
        total += count;
    }
    std::cout << "total: " << total << "\n\n";
}



//used to fill the magic boards
//also is the before for the video

U64 slowSlider(int square, U64 blockers, const int directions[4][2]) {
    U64 attacks = 0;

    for (int d = 0; d < 4; d++) {
        int rankStep = directions[d][0];
        int fileStep = directions[d][1];

        int rank = square / 8 + rankStep;
        int file = square % 8 + fileStep;

        while (rank >= 0 && rank < 8 && file >= 0 && file < 8) {
            int target = squareOf(rank, file);
            attacks |= bit(target);

            if (isSet(blockers, target))
                break;          

            rank += rankStep;
            file += fileStep;
        }
    }
    return attacks;
}
U64 slowRookAttacks(int square, U64 blockers) {
    const int directions[4][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
    return slowSlider(square, blockers, directions);
}
U64 slowBishopAttacks(int square, U64 blockers) {
    const int directions[4][2] = { {1, 1}, {1, -1}, {-1, 1}, {-1, -1} };
    return slowSlider(square, blockers, directions);
}

// Random 64-bit numbers, used to search for magics
U64 random64() {
    static U64 state = 1234567890123456789ULL;
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}