#include "board.h"
#include "search.h"
#include <iostream>
#include <vector>
#include <sstream>

// Build a bitboard from square names
U64 squares(std::vector<std::string> names) {
    U64 bb = 0;
    for (const std::string& name : names)
        bb = bb | bit(squareFromName(name));
    return bb;
}

// Test: compare what your code made with the correct answer.
// Prints PASS, or FAIL plus both boards to see the difference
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

void checkMove(std::string testName, Move got, std::string expected) {
    std::string text = moveToString(got);
    if (text == expected)
        std::cout << "PASS  " << testName << "\n";
    else
        std::cout << "FAIL  " << testName << "   got " << text << ", expected " << expected << "\n";
}

// plays a move like "e2e4" on the board, for the tests
void playMove(Board& board, const std::string& text) {
    MoveList list;
    generateMoves(board, list);

    for (int i = 0; i < list.count; i++) {
        if (moveToString(list.moves[i]) == text) {
            makeMove(board, list.moves[i]);
            return;
        }
    }
}

void runTests() {

    useQuiescence = false;
    useTT = false;
    useNullMove = false;
    useLMR = false;
    useCheckExtension = false;
    usePesto = false;
    useDraws = false;
    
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



    loadFEN(board, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    checkNumber("eval start position", evaluate(board), 0);

    loadFEN(board, "rnb1kbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    checkNumber("eval white up a queen", evaluate(board), 900);

    loadFEN(board, "rnb1kbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1");
    checkNumber("eval same, black to move", evaluate(board), -900);


    loadFEN(board, "4k3/8/8/3q4/8/8/3R4/4K3 w - - 0 1");
    checkMove("depth 1 takes the free queen", findBestMoveMinimax(board, 1), "d2d5");

    loadFEN(board, "6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1");
    checkMove("depth 2 finds mate in 1", findBestMoveMinimax(board, 2), "a1a8");
    checkNumber("mate score", minimax(board, 2, 0), MATE_SCORE - 1);
    checkMove("alpha-beta finds the same mate", findBestMove(board, 2), "a1a8");

    // pawn on d5 is defended by c6
    loadFEN(board, "4k3/8/2p5/3p4/8/8/8/3QK3 w - - 0 1");
    checkMove("depth 1 grabs the defended pawn", findBestMoveMinimax(board, 1), "d1d5");
    checkNumber("depth 2 sees the recapture (score)", minimax(board, 2, 0), 700);

    // minimax vs alpha-beta: same score, far fewer positions
    loadFEN(board, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");

    nodes = 0;
    int minimaxScore = minimax(board, 4, 0);
    long long minimaxNodes = nodes;

    nodes = 0;
    int alphaBetaScore = alphaBeta(board, 4, -INFINITY_SCORE, INFINITY_SCORE, 0);
    long long alphaBetaNodes = nodes;

    checkNumber("alpha-beta gives the same score", alphaBetaScore, minimaxScore);
    std::cout << "minimax nodes:    " << minimaxNodes << "\n";
    std::cout << "alpha-beta nodes: " << alphaBetaNodes << "\n";

    loadFEN(board, "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");

    useMoveOrdering = false;
    nodes = 0;
    int unorderedScore = alphaBeta(board, 5, -INFINITY_SCORE, INFINITY_SCORE, 0);
    long long unorderedNodes = nodes;

    useMoveOrdering = true;
    nodes = 0;
    int orderedScore = alphaBeta(board, 5, -INFINITY_SCORE, INFINITY_SCORE, 0);
    long long orderedNodes = nodes;

    checkNumber("ordering keeps the same score", orderedScore, unorderedScore);
    std::cout << "nodes without ordering: " << unorderedNodes << "\n";
    std::cout << "nodes with ordering:    " << orderedNodes << "\n";


    useQuiescence = true;
    std::string kiwipete = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";

    loadFEN(board, kiwipete);
    checkNumber("hash after loadFEN", board.hash == computeHash(board), 1);
    checkNumber("perft still correct", perft(board, 3), 97862);

    // random games: the fast hash must always match the slow one
    int wrongHashes = 0;
    for (int game = 0; game < 200; game++) {
        loadFEN(board, kiwipete);
        for (int ply = 0; ply < 60; ply++) {
            MoveList list;
            generateMoves(board, list);

            Board next = board;
            if (!makeMove(next, list.moves[random64() % list.count])) continue;
            board = next;
            if (board.hash != computeHash(board)) wrongHashes++;
        }
    }
    checkNumber("wrong hashes", wrongHashes, 0);

    // same position, different move order
    Board first, second;
    loadFEN(first, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    second = first;
    playMove(first, "g1f3");  playMove(first, "g8f6");  playMove(first, "b1c3");
    playMove(second, "b1c3"); playMove(second, "g8f6"); playMove(second, "g1f3");
    checkNumber("transposition gives same hash", first.hash == second.hash, 1);

    loadFEN(board, kiwipete);
    useTT = false;
    nodes = 0;
    findBestMove(board, 5);
    int scoreWithout = rootScore;
    std::cout << "nodes without TT: " << nodes << "\n";

    useTT = true;
    clearTT();
    nodes = 0;
    findBestMove(board, 5);
    std::cout << "nodes with TT:    " << nodes << "\n";
    checkNumber("TT keeps the same score", rootScore, scoreWithout);


    // pawns only: a null move is not allowed here
    loadFEN(board, "8/8/8/3k4/8/3K4/3P4/8 w - - 0 1");
    checkNumber("no pieces, no null move", hasPieces(board), 0);

    // the hash after a null move must match one made from scratch
    loadFEN(board, "rnbqkbnr/ppp1pppp/8/8/3pP3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    makeNullMove(board);
    checkNumber("null move hash", board.hash == computeHash(board), 1);

    useNullMove = true;
    useLMR = true;
    useCheckExtension = true;
    loadFEN(board, "6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1");
    clearTT();
    checkMove("still finds mate in 1", findBestMove(board, 4), "a1a8");

    loadFEN(board, kiwipete);
    useNullMove = false;
    useLMR = false;
    useCheckExtension = false;
    clearTT();
    nodes = 0;
    findBestMove(board, 6);
    long long before = nodes;

    useNullMove = true;
    useLMR = true;
    clearTT();
    nodes = 0;
    findBestMove(board, 6);
    std::cout << "depth 6 nodes: " << before << " -> " << nodes << "\n";

    useCheckExtension = true;
    clearTT();
    nodes = 0;
    findBestMove(board, 6);
    std::cout << "with check extension: " << nodes << "\n";


    loadFEN(board, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    historyCount = 0;
    checkNumber("no repetition at start", isRepetition(board), 0);

    for (std::string move : { "g1f3", "g8f6", "f3g1", "f6g8" }) {
        history[historyCount++] = board.hash;
        playMove(board, move);
    }
    checkNumber("knights back home = repetition", isRepetition(board), 1);
    historyCount = 0;

    loadFEN(board, "4k3/2p5/8/P2P4/8/8/7p/4K3 w - - 0 1");
    checkNumber("a5 is passed", isPassed(32, WHITE, board.pieces[BP]), 1);
    checkNumber("d5 is not passed", isPassed(35, WHITE, board.pieces[BP]), 0);
    checkNumber("h2 is passed", isPassed(15, BLACK, board.pieces[WP]), 1);

    useDraws = true;
  
}

const std::string START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

// "e2e4" -> the matching move from the move list
Move parseMove(Board& board, const std::string& text) {
    MoveList list;
    generateMoves(board, list);

    for (int i = 0; i < list.count; i++) {
        if (moveToString(list.moves[i]) == text)
            return list.moves[i];
    }
    return NO_MOVE;
}


void handlePosition(Board& board, std::istringstream& input) {
    historyCount = 0;
    std::string word;
    input >> word;

    if (word == "startpos") {
        loadFEN(board, START_FEN);
        input >> word;                      
    }
    else if (word == "fen") {
        std::string fen, part;
        while (input >> part && part != "moves")
            fen += part + " ";
        loadFEN(board, fen);
        word = part;
    }

    if (word == "moves") {
        std::string moveText;
        while (input >> moveText) {
            Move move = parseMove(board, moveText);
            history[historyCount++] = board.hash;
            makeMove(board, move);
        }
    }
}
//Test check (To be done in terminal)
void handleGo(Board& board, std::istringstream& input) {
    int depth = 64;
    int moveTime = 0;
    int myTime = 0, myInc = 0;

    std::string word;
   while (input >> word) {
        if (word == "infinite" || word == "ponder")
            continue;                 // words with no number after them

        int value;
        if (!(input >> value))
            break;

        if (word == "depth")    depth = value;
        if (word == "movetime") moveTime = value;
        if (word == "wtime" && board.side == WHITE) myTime = value;
        if (word == "btime" && board.side == BLACK) myTime = value;
        if (word == "winc"  && board.side == WHITE) myInc = value;
        if (word == "binc"  && board.side == BLACK) myInc = value;
    }

    int timeMs = moveTime;
    if (myTime > 0) timeMs = myTime / 30 + myInc / 2;      // spend about 1/30 of the clock

    Move best = think(board, timeMs, depth);
    std::cout << "bestmove " << moveToString(best) << std::endl;
}

void uciLoop() {
    Board board;
    loadFEN(board, START_FEN);

    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        std::string command;
        input >> command;

        if (command == "uci") {
            std::cout << "id name MyEngine\n";        
            std::cout << "id author me\n";
            std::cout << "uciok" << std::endl;
        }
        else if (command == "isready")    std::cout << "readyok" << std::endl;
        else if (command == "ucinewgame") { loadFEN(board, START_FEN); clearTT(); }
        else if (command == "position")   handlePosition(board, input);
        else if (command == "go")         handleGo(board, input);
        else if (command == "quit")       break;

        // my own commands, for testing and filming
        else if (command == "d")          printBoard(board);
        else if (command == "test")       runTests();
        else if (command == "perft") {
            int depth;
            input >> depth;
            perftDivide(board, depth);
        }
    }
}

int main() {
    initLeaperTables();
    initMagics();
    initZobrist();

    uciLoop();
    return 0;
}