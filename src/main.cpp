#undef min
#undef max
#include <iostream>
#include <string>
#include <sstream>
#include <array>
#include <assert.h>
#include <vector>
#include <optional>
#include <unordered_map>
#include <random>
#include <fstream>

#include "globals.h"

#include <tbprobe.h>

#include "GameState.h"
#include "Piece.h"
#include "BoardView.h"


#ifndef NOGUI
#include <SDL3/SDL.h>
#include <SDL3/SDL_image.h>
#pragma comment(lib,"SDL3.lib")
#pragma comment(lib,"SDL3_image.lib")
#undef main
#endif

#include <string_view>
#include "TraductusException.h" 
#include "GUI_Game.h"

#include "Process.h"
#include "UCI_Codec.h"
#include "Search.h"
#include "UCI_Printer.h"

void UCI()
{
	GameState gameState = GameState::newGame();
	std::stringstream id;
	id
		<< "id name Traductus Chess v0.6\n"
		<< "id author jaguapard\n\n"
		<< "option name Hash type spin default 256 min 1 max 33554432\n"
		<< "option name SyzygyPath type string default <empty>\n"
		<< "option name Null move pruning type check default true\n"
		<< "uciok\n";
	std::cout << id.str() << "\n";
	while (true)
	{
		std::string line, cmd;
		std::stringstream lineStream;

		std::getline(std::cin, line);
		lineStream.str(line);
		lineStream >> cmd;

		if (cmd == "uci") std::cout << id.str();
		else if (cmd == "isready") std::cout << "readyok\n";
		else if (cmd == "ucinewgame")
		{
			globals.transpositionTable.clear();
			gameState.reset();
		}
		else if (cmd == "position")
		{
			size_t movesPos = line.find("moves ");
			std::string initial = line.substr(9, movesPos);
			std::stringstream followup;
			if (movesPos != std::string::npos)
			{
				followup << line.substr(movesPos + 6);
			}

			if (initial.starts_with("startpos")) gameState.reset();
			else if (initial.starts_with("fen")) gameState = GameState::fromFEN(initial.substr(4));
			else throw TraductusException("Incorrect UCI initial position, no startpos or fen token found");

			std::string moveStr;
			int moveCounter = 0;
			while (followup >> moveStr)
			{
				std::string src = moveStr.substr(0, 2);
				std::string dst = moveStr.substr(2, 2);

				Move move(Square(src), Square(dst), MoveType::MOVE_TO_SQUARE);
				Piece srcPiece = gameState.getPieceAt(move.from);
				Piece dstPiece = gameState.getPieceAt(move.to);
				if (moveStr.length() > 4)
				{
					if (moveStr[4] == 'q') move.type = MoveType::MOVE_AND_PROMOTE_TO_QUEEN;
					else if (moveStr[4] == 'n') move.type = MoveType::MOVE_AND_PROMOTE_TO_KNIGHT;
					else if (moveStr[4] == 'r') move.type = MoveType::MOVE_AND_PROMOTE_TO_ROOK;
					else if (moveStr[4] == 'b') move.type = MoveType::MOVE_AND_PROMOTE_TO_BISHOP;
					else throw TraductusException("Unexpected symbols after UCI move not matching promotion symbols: " + moveStr.substr(4));
				}

				if (srcPiece.type == PieceType::KING && abs(move.from.x - move.to.x) > 1)
				{
					if (moveStr == "e1g1") move.type = MoveType::WHITE_KINGSIDE_CASTLE;
					else if (moveStr == "e1c1") move.type = MoveType::WHITE_QUEENSIDE_CASTLE;
					else if (moveStr == "e8g8") move.type = MoveType::BLACK_KINGSIDE_CASTLE;
					else if (moveStr == "e8c8") move.type = MoveType::BLACK_QUEENSIDE_CASTLE;
					else throw TraductusException("UCI wrong castling: " + moveStr);
				}

				MoveResult result = gameState.tryCommitMove(move);
				if (!result.applied) throw TraductusException((std::stringstream() << "UCI illegal move: " << moveStr << " at position " << moveCounter << ": " << StringifyEnum(result.checkStatus)).str());
				gameState.updateStatus();
				moveCounter++;
			}
		}

		else if (cmd == "go")
		{
			SearchParams params;
			std::string token;
			uint64_t wtime = 0, winc = 0, btime = 0, binc = 0;
			while (lineStream >> token)
			{
				if (token == "depth") lineStream >> params.maxDepth;
				else if (token == "wtime") lineStream >> wtime;
				else if (token == "btime") lineStream >> btime;
				else if (token == "winc") lineStream >> winc;
				else if (token == "binc") lineStream >> binc;
				else if (token == "nodes") lineStream >> params.nodeBudget;
			}

			uint64_t time = wtime, inc = winc;
			if (!gameState.st.whitesTurn) { time = btime; inc = binc; };
			if (time)
			{
				double timeSec = double(time) / 1e3;
				double incSec = double(inc) / 1e3;
				uint64_t softDeadlineNs = 1e9 * (timeSec / 10 + incSec / 2);
				uint64_t hardDeadlineNs = 1e9 * (timeSec / 4 + incSec / 2);
				auto now = std::chrono::steady_clock::now();
				params.softDeadline = now + std::chrono::nanoseconds(softDeadlineNs);
				params.hardDeadline = now + std::chrono::nanoseconds(hardDeadlineNs);
			}

			SearchReturn search = Search(gameState).findBestMove(params);
			std::cout << UCI_Printer::serializeWithLineDedup(search.uci) << "\n";
		}
		else if (cmd == "setoption")
		{
			[&]() {
				size_t namePos = line.find("name ");
				size_t valuePos = line.find("value ");
				if (namePos == std::string::npos) { std::cout << "setoption: name not found\n"; return; }
				if (valuePos == std::string::npos) { std::cout << "setoption: value not found\n"; return; }
				if (namePos > valuePos) { std::cout << "setoption: value comes before name,  this is not supported\n"; return; }

				std::string name = line.substr(namePos + 5, valuePos - namePos - 6);
				std::string value = line.substr(valuePos + 6);
				if (name.empty()) { std::cout << "setoption: name empty\n"; return; };
				if (value.empty()) { std::cout << "setoption: value empty\n"; return; };
				if (name == "Null Move Pruning")
				{
					if (value == "0" || value == "false") globals.nullMovePruningAllowed = false;
					else if (value == "1" || value == "true") globals.nullMovePruningAllowed = true;
					else { std::cout << "setoption: cannot parse " << value << " as bool.\n"; return; }
					std::cout << "info string Null move pruning " << (globals.nullMovePruningAllowed ? "enabled" : "disabled") << "\n";
				}
				else if (name == "SyzygyPath")
				{
					if (!tb_init(value.c_str()) || TB_LARGEST < 3) std::cout << "info string Failed to load tablebases from path " << value << "\n";
					else std::cout << "info string Successfully loaded " << TB_LARGEST << "-man tablebases.\n";
				}
				else if (name == "Hash")
				{
					uint64_t hashMiB = 0;
					std::stringstream sx(value);
					if (sx >> hashMiB)
					{
						if (hashMiB >= 1)
						{
							globals.transpositionTable.resizeToMemoryAllowance(hashMiB * 1048576);
							std::cout << "info string Successfully resized hash table to " << hashMiB << " MiB\n";
						}
						else
						{
							globals.transpositionTable.resizeToMemoryAllowance(1 * 1048576);
							std::cout << "info string Too small hash table input size, instead resizing to " << 1 << " MiB\n";
						}
					}
					else
					{
						std::cout << "info string value had no integer, ignoring setoption\n";
					}
				}
				else std::cout << "Unsupported option: " << name << "\n";
			}();
		}
		else if (cmd == "quit") return;
		else std::cout << "Unknown input ignored.\n";
	}
}

struct Sentinel
{
	~Sentinel()
	{
		tb_free();
	}
};

std::wstring extendAsciiStr(const std::string& s)
{
	std::wstring ret;
	for (auto& it : s) ret.push_back(it);
	return ret;
}

#ifndef UCI_ONLY
void exam(std::string runName, uint64_t nodeBudget, uint64_t workerId, uint64_t engineDepth)
{
	const char* stockfishPath = getenv("TRADUCTUS_EXAM_STOCKFISH_EXE_PATH");
	if (!stockfishPath) throw TraductusException("Exam mode: TRADUCTUS_EXAM_STOCKFISH_EXE_PATH environment variable not found. The exam cannot continue.");

	Process stockfish(extendAsciiStr(stockfishPath));
	stockfish.write("uci\n");
	std::cout << stockfish.readUntil("uciok\r\n");
	stockfish.write("setoption name UCI_ShowWDL value true\nisready\n");
	std::cout << stockfish.readUntil("readyok\r\n");

	std::vector<Move> plyHistory;
	GameState gameState;
	std::random_device rd();
	std::mt19937_64 mt(workerId);

	bool reset = true;

	auto stockfish_search = [&](std::optional<Move> continuation = {}) {
		std::stringstream ss;
		ss << "position startpos";
		if (!plyHistory.empty())
		{
			ss << " moves ";
			for (auto& it : plyHistory) ss << it.toUCI() << " ";
		}
		ss << "\n";
		ss << "go nodes " << nodeBudget;
		//ss << "go depth 18";
		if (continuation) ss << " searchmoves " << continuation->toUCI();
		ss << "\n";
		//std::cout << ss.str();
		stockfish.write(ss.str());

		std::string response = stockfish.readUntil("bestmove ");
		response += stockfish.readUntil("\n"); //DO NOT put it together with bestmove read, it evaluates right to left for some reason
		return UCI_Codec(response, &gameState);
	};

	std::ofstream f;
	{
		std::stringstream ss;
		ss << runName << "_" << workerId << ".csv";
		f.open(ss.str());
	}

	f << "Ply,Game,FEN,Ref move,Eng move,CP Ref,CP Eng,CPL,Ref W,Ref D,Ref L,Eng W,Eng D,Eng L,WDL Ref,WDL Eng,WDL Loss\n";
	uint64_t gameCounter = 0;
	while (true)
	{
		if (reset)
		{
			++gameCounter;
			reset = false;
			gameState.reset();
			plyHistory.clear();
			stockfish.write("ucinewgame\nisready\n");
			//std::cout << 
			stockfish.readUntil("readyok\r\n");
		}

		DerivedData dd(gameState);
		gameState.updateStatus(&dd);
		if (*gameState.gameStatus != GameStatus::ONGOING)
		{
			std::cout << StringifyEnum(*gameState.gameStatus);
			reset = true;
			continue;
		}

		std::uniform_int_distribution<size_t> distr(0, dd.legalMoves.size() - 1);
		Move pickedMove = dd.legalMoves[distr(mt)];
		plyHistory.push_back(pickedMove);
		gameState.makeMove(pickedMove);
		if (plyHistory.size() < 10) continue; //don't evaluate openings
		if (plyHistory.size() > 150 || std::popcount(gameState.st.board.black | gameState.st.board.white) < 6) //endgame is described by tablebases, skip, also drop games going on too long
		{
			reset = true;
			continue;
		}

		UCI_Codec stockfishInitial = stockfish_search();

		SearchParams params;
		params.maxDepth = engineDepth;
		SearchReturn search = Search(gameState).findBestMove(params);

		UCI_Codec ref = stockfishInitial, eng;
		/*f << plyCounter << "," << gameCounter << "," << gameState.toFEN() << "," << stockfishInitial.bestmove.value().toUCI() << "," << search.bestMove.toUCI() << "," <<
			stockfishInitial.infoLines.back().cp.value() << "," << stockfishCo*/
		//std::cout << "\nFEN: " << gameState.toFEN() << "\n";
		//std::cout << "Stockfish picked " << stockfishInitial.bestmove.value().toUCI() << ", engine picked: " << search.bestMove.toUCI() << "\n";
		if (search.uci.bestmove.value() != stockfishInitial.bestmove)
		{
			UCI_Codec stockfishContinuation = stockfish_search(stockfishInitial.bestmove.value());
			UCI_Codec stockfishGrading = stockfish_search(search.uci.bestmove.value());

			//TODO: for now, only note evals for non-mates. Don't know how to compare mate vs cp yet
			if (stockfishContinuation.infoLines.back().cp && stockfishGrading.infoLines.back().cp)
			{
				ref = stockfishContinuation;
				eng = stockfishGrading;
				//std::cout << "Stockfish continuation: " << stockfishContinuation.infoLines.back().cp.value() << ", engine continuation: " << stockfishGrading.infoLines.back().cp.value() << " (" << -cpl << ")" << "\n";
			}
			else continue;
		}
		else if (!ref.infoLines.back().cp) continue;
		else
		{
			eng = ref;
			//std::cout << "Engine and Stockfish chose the same move.\n";
		}

		int64_t refEval = ref.infoLines.back().cp.value();
		int64_t engEval = eng.infoLines.back().cp.value();
		int64_t cpl = refEval - engEval;
		std::array<uint64_t, 3> refWDL = ref.infoLines.back().wdl.value(), engWDL = eng.infoLines.back().wdl.value();
		
		double wdlScoreRef = refWDL[0] + refWDL[1] * 0.5;
		double wdlScoreEng = engWDL[0] + engWDL[1] * 0.5;
		double wdlLoss = wdlScoreRef - wdlScoreEng;
		//f << "Move,Game,FEN,Ref move,Eng move,CP Ref,CP Eng,CPL,RW,RD,RL,EW,ED,EL,WDL Ref,WDL Eng,WDL Loss\n";
		f << plyHistory.size() << "," << gameCounter << "," << gameState.toFEN() << "," << ref.bestmove->toUCI() << "," << eng.bestmove->toUCI() << "," << refEval << "," << engEval << "," << cpl << "," <<
			refWDL[0] << "," << refWDL[1] << "," << refWDL[2] << "," << engWDL[0] << "," << engWDL[1] << "," << engWDL[2] << "," << wdlScoreRef << "," << wdlScoreEng << "," << wdlLoss << std::endl;
	}
}
#endif

Globals globals;
int main(int argc, char** argv)
{
	globals.init();
	std::cout << "Traductus Chess engine.\n";
	Sentinel tablebaseNannyDontRemoveMe;
	bool tablebaseLoaded = [&]()
	{
		const char* tableBasePath = getenv("TRADUCTUS_ENDGAME_TABLES_PATH");
		if (!tableBasePath) { std::cerr << "TRADUCTUS_ENDGAME_TABLES_PATH environment variable not found" << "\n"; return false; }
		if (!tb_init(tableBasePath) || TB_LARGEST < 3) return false;
		return true;
	}();
	if (tablebaseLoaded) std::cout << "Successfully loaded endgame tablebases for up to " << TB_LARGEST << " pieces.\n";
	else std::cerr << "Failed to initialize endgame tablebases from default path.\nTablebase probing will be disabled until UCI option SyzygyPath is set to valid Syzygy tablebase path.\n";
	
	try
	{
#ifdef UCI_ONLY
		UCI();
		return 0;
#else

		std::string line;
		while (true)
		{
			std::cout << "Input a command:\n" <<
				"uci - start the engine in UCI mode\n" <<
				"fen [FEN string] - launch GUI and import a position from FEN string. Engine will be disabled, but can be reenabled manually.\n" <<
				"help - displays this message again\n" <<
				"exam [run name] [worker id (int)] [Engine depth] [Stockfish node budget] - runs the engine in exam mode. It will compare it's best move picks with reference engine and log it's centipawn loss.\n"
				"Other inputs will launch GUI, allowing you to play vs the engine from standard chess starting position.\n" <<
				"Your input: ";

			std::getline(std::cin, line);
			if (line != "help") break;
		}
		if (line == "uci")
		{
			UCI();
			return 0;
		}
		if (line.starts_with("exam"))
		{
			std::stringstream ss(line.substr(4));
			uint64_t nodeBudget = 500'000, engineDepth = 5, workerId = -1;
			std::string runName = "unnamed_run";
			ss >> runName >> workerId >> engineDepth >> nodeBudget;
			if (workerId == -1) throw TraductusException("Worker ID for exam mode unspecified");
			exam(runName, nodeBudget, workerId, engineDepth);
			return 0;
		}
#endif //UCI_ONLY
#ifndef NOGUI
#ifndef UCI_ONLY
		std::cout << "Lanching GUI...\n";

		SDL_Window* wnd;
		SDL_Renderer* rend;
		int w = 1080, h = 1080;
		SDL_CreateWindowAndRenderer("Traductus the Chess Engine", w, h, 0, &wnd, &rend);
		SDL_SetRenderVSync(rend, 1);
		globals.initGUI(rend);
		SDL_SetRenderDrawBlendMode(rend, SDL_BLENDMODE_BLEND);

		std::optional<GUI_Game> guiGameInProgress = GUI_Game(rend, w, h);
		//state = GameState::fromFEN("rnb1kbnr/pppp1ppp/4p3/8/3Pq3/4B1P1/PPP2P1P/RN1QKBNR b KQkq - 1 4"); //queen blundering
		//state = GameState::fromFEN("rnbqkbnr/pppp3p/4p3/5pp1/5P2/5NPB/PPPPP2P/RNBQK2R w KQkq - 0 5"); //castling test
		//state = GameState::fromFEN("4k3/2p3P1/p2pb3/5p2/1P2p3/B1N3P1/P2P4/R3K2R w KQkq - 0 27");
		//state = GameState::fromFEN("8/2p5/pk1p2R1/Q7/1P6/B1N1P1P1/R7/4K3 b KQkq - 2 35");
		//state = GameState::fromFEN("1nbk2nr/prppqppp/8/1p1N4/3PP2P/P4P2/1P1Q2P1/2KR1BNR b kq - 4 14");
		//state = GameState::fromFEN("1k4n1/6PP/4R3/1p6/1P6/8/P1K5/8 b kq - 0 56");
		//state = GameState::fromFEN("8/8/8/2K2k2/8/8/8/8 w - - 0 1"); //king vs king test
		//state = GameState::fromFEN("8/8/1k6/5N2/1r6/6B1/5K2/8 b - - 0 1"); //5-piece endgame test
		//state = GameState::fromFEN("7k/5K2/6Q1/8/8/8/8/8 w - - 0 1"); //checkmate detection test
		//state = GameState::fromFEN("rnb1kb1r/pp1ppppp/8/2qpP3/5P2/5N2/PPPPQ1PP/R1B1KB1R b KQk - 1 7"); //another queen blunder
		//state = GameState::fromFEN("rnb1kb1r/pp1ppppp/8/3pP3/3P1P2/5N2/PPq1Q1PP/R1B1KB1R b KQk d3 0 8"); //direct followup of queen blunder
		//state = GameState::fromFEN("rnb1k2r/pppp1p1p/3b1q2/3P1p2/3N4/6PB/PPP4P/R1BQK2R b KQkq - 0 11"); //wrong checks
		//state = GameState::fromFEN("8/kQ6/2K5/8/8/8/8/8 b - - 6 61"); //mate garbage
		//state = GameState::fromFEN("8/8/8/2k5/4b1p1/5q2/p1p4K/8 b - - 97 533"); //mate avoidance, here black can mate with Qg2# or Qf2# but choses to delay
		//state = GameState::fromFEN("6nn/p1p1p1p1/1p1p1p1p/8/8/2k5/K1p5/8 b - - 0 1"); //underpromotion test: promoting to queen is stalemate. More pieces to avoid endgame lookup. ...c1=R, then king only has Ka3, Ra1#
		//state = GameState::fromFEN("r6k/3n4/3n4/8/bb1R2pp/8/3N4/K2B4 w - - 0 1"); //Rook move test
		//state = GameState::fromFEN("rb5k/3n4/3n3Q/8/bb1B1Bpp/8/KR1N4/3B4 w - - 0 1"); //bishop move test
		//state = GameState::fromFEN("7k/8/8/7R/8/8/8/K7 w - - 0 1");
		// "8/7p/7k/4Q2p/6r1/6PK/8/8 w - - 5 59" //draw by threefold repetition blunder. White to move. v0.5-pre5, depth 7, white's turn has eval +7.88, but Qf6+, Rg6, Qf8+, Rg7 repeats
		if (line.substr(0,3) == "fen")
		{
			std::cout << "Inputting FEN...\n";
			guiGameInProgress->loadFEN(line.substr(4));
			guiGameInProgress->engineEnabled = false;
		}

		
		while (true)
		{
			SDL_Event event;
			while (SDL_PollEvent(&event))
			{
				if (guiGameInProgress) guiGameInProgress->handleEvent(event);
			}

			SDL_SetRenderDrawColor(rend, 0, 0, 0, 255);
			SDL_RenderClear(rend);
			if (guiGameInProgress)
			{
				guiGameInProgress->update();
				guiGameInProgress->draw();
			}
			SDL_RenderPresent(rend);
		}

		//auto legal = state.getAllLegalMoves();
		return 0;
#endif //UCI_ONLY
#endif //NOGUI
	}
	catch (const TraductusException& e)
	{
		std::cerr << e.asString() << "\n";
		return -1;
	}
	catch (const std::exception& e)
	{
		std::cerr << "std exception: " << e.what() << "\n";
		return -1;
	}
}