/*
chess-engine/              ← main folder
│
├── src/                   ← all code goes here
│   ├── types.h
│   ├── board.h
│   ├── board.cpp
│   ├── search.h
│   ├── search.cpp
│   └── main.cpp
│
├── README.md              ← added at the end, for GitHub
├── CMakeLists.txt         ← added at the end, for GitHub
└── .gitignore             ← added at the end, for GitHub
*/

#include "board.h"
#include "search.h"
#include <iostream>
#include <vector>

// Build a bitboard from square names, e.g. squares({"b3", "c2"})
U64 squares(std::vector<std::string> names) {
    U64 bb = 0;
    for (const std::string& name : names)
        bb = bb | bit(squareFromName(name));
    return bb;
}

// Test: compare what your code made with the correct answer.
// Prints PASS, or FAIL plus both boards so you can see the difference.
void check(std::string testName, U64 got, U64 expected) {
    if (got == expected) {
        std::cout << "PASS  " << testName << "\n";
        return;
    }

    std::cout << "FAIL  " << testName << "\n";
    std::cout << "your board:\n";
    printBitboard(got);
    std::cout << "correct board:\n";
    printBitboard(expected);
}

// Same, for plain numbers.
void checkNumber(std::string testName, int got, int expected) {
    if (got == expected)
        std::cout << "PASS  " << testName << "\n";
    else
        std::cout << "FAIL  " << testName << "   got " << got << ", expected " << expected << "\n";
}

int main() {
    initLeaperTables();
    initMagics();

    // white pawns: should show the full 2nd rank
    printBitboard(squares({ "a2", "b2", "c2", "d2", "e2", "f2", "g2", "h2" }));

    check("knight a1", knightAttacks[squareFromName("a1")], squares({ "b3", "c2" }));
    check("knight b1", knightAttacks[squareFromName("b1")], squares({ "a3", "c3", "d2" }));
    check("knight h8", knightAttacks[squareFromName("h8")], squares({ "g6", "f7" }));
    checkNumber("knight d4 has 8", countBits(knightAttacks[squareFromName("d4")]), 8);

    check("king a1", kingAttacks[squareFromName("a1")], squares({ "a2", "b2", "b1" }));
    check("king h8", kingAttacks[squareFromName("h8")], squares({ "g8", "g7", "h7" }));
    checkNumber("king d4 has 8", countBits(kingAttacks[squareFromName("d4")]), 8);

    check("white pawn a2", pawnAttacks[WHITE][squareFromName("a2")], squares({ "b3" }));
    check("white pawn h2", pawnAttacks[WHITE][squareFromName("h2")], squares({ "g3" }));
    check("black pawn h7", pawnAttacks[BLACK][squareFromName("h7")], squares({ "g6" }));
    check("black pawn d5", pawnAttacks[BLACK][squareFromName("d5")], squares({ "c4", "e4" }));
    Board board;

    loadFEN(board, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    printBoard(board);

    loadFEN(board, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    printBoard(board);

    MoveList list;

    loadFEN(board, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    checkNumber("f3 attacked by white", isSquareAttacked(board, squareFromName("f3"), WHITE), 1);
    checkNumber("e4 attacked by white", isSquareAttacked(board, squareFromName("e4"), WHITE), 0);
    checkNumber("f6 attacked by black", isSquareAttacked(board, squareFromName("f6"), BLACK), 1);
    checkNumber("e5 attacked by black", isSquareAttacked(board, squareFromName("e5"), BLACK), 0);

    generateMoves(board, list);
    checkNumber("start position moves", list.count, 20);

    list.count = 0;
    loadFEN(board, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    generateMoves(board, list);
    checkNumber("kiwipete moves", list.count, 48);

    list.count = 0;
    loadFEN(board, "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
    generateMoves(board, list);
    checkNumber("position 3 pseudo-legal moves", list.count, 16);

    loadFEN(board, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    checkNumber("start perft 1", perft(board, 1), 20);
    checkNumber("start perft 2", perft(board, 2), 400);
    checkNumber("start perft 3", perft(board, 3), 8902);
    checkNumber("start perft 4", perft(board, 4), 197281);
    checkNumber("start perft 5", perft(board, 5), 4865609);

    loadFEN(board, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    checkNumber("kiwipete perft 1", perft(board, 1), 48);
    checkNumber("kiwipete perft 2", perft(board, 2), 2039);
    checkNumber("kiwipete perft 3", perft(board, 3), 97862);
    checkNumber("kiwipete perft 4", perft(board, 4), 4085603);

    loadFEN(board, "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
    checkNumber("position 3 perft 5", perft(board, 5), 674624);
    return 0;
}