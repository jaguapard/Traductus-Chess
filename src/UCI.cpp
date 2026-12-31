#include "UCI.h"
#include "GameState.h"
#include <iostream>
#include "TraductusException.h"
#include "SearchManager.h"
#include "globals.h"
#include <tbprobe.h>
#include <memory>
#include "GameState.h"

void UCI::enter()
{
	GameState gameState = GameState::newGame();
	std::stringstream id;
	id
		<< "id name Traductus Chess v0.7\n"
		<< "id author jaguapard\n\n"
		<< "option name Hash type spin default 256 min 1 max 33554432\n"
		<< "option name Move Overhead type spin default " << globals.moveOverheadMs << " min 0\n"
		<< "option name SyzygyPath type string default <empty>\n"
		<< "option name Null move pruning type check default true\n"
		<< "option name Ponder type check default false\n"
		<< "option name Clear Hash type button\n"
		<< "uciok\n";
	std::cout << id.str() << "\n";

	typedef std::pair<std::shared_ptr<Search>, Clock> ponder_t;
	std::optional<ponder_t> ponderInProgress;
	Clock prevClock;
	while (true)
	{
		std::string line, cmd;
		std::stringstream lineStream;

		std::getline(std::cin, line);
		auto now = std::chrono::steady_clock::now();
		lineStream.str(line);
		lineStream >> cmd;

		if (cmd == "uci") std::cout << id.str();
		else if (cmd == "isready") std::cout << "readyok\n";
		else if (cmd == "Clear Hash") globals.transpositionTable.clear();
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
				Move move = Move::fromUCI(moveStr, gameState);
				MoveResult result = gameState.tryCommitMove(move);
				if (!result.applied) throw TraductusException((std::stringstream() << "UCI illegal move: " << moveStr << " at position " << moveCounter << ": " << StringifyEnum(result.checkStatus)).str());
				gameState.updateStatus();
				moveCounter++;
			}
		}

		else if (cmd == "stop")
		{
			if (ponderInProgress)
			{
				auto& search = ponderInProgress->first;
				search->stopFlag = true;
				search->waitUntilDone();
				auto res = search->getResults();
				std::cout << "\nbestmove " << res.bestmove.toUCI() << "\n";
				ponderInProgress = std::nullopt;
			}
		}

		else if (cmd == "ponderhit") //set time limits for ongoing search
		{
			if (!ponderInProgress) throw TraductusException("ponderhit command while no ponder search is running");
			auto search = ponderInProgress->first;
			SearchBudgets budgets;
			calculateDeadlines(budgets, ponderInProgress->second, gameState);
			search->setBudgets(budgets);
			search->waitUntilDone();

			SearchResults results = search->getResults();
			std::cout << "\nbestmove " << results.bestmove.toUCI();
			if (results.ponder.isValid()) std::cout << " ponder " << results.ponder.toUCI();
			std::cout << "\n";
			ponderInProgress = std::nullopt;
		}

		else if (cmd == "fen") //non-standard: extract FEN of current position
		{
			std::cout << gameState.toFEN() << "\n";
		}
		else if (cmd == "go")
		{
			SearchBudgets budgets;
			std::string token;
			Clock currClock;
			bool ponder = false;
			uint64_t movetime = 0;
			while (lineStream >> token)
			{
				if (token == "depth") lineStream >> budgets.maxDepth;
				else if (token == "wtime") lineStream >> currClock.wtime;
				else if (token == "btime") lineStream >> currClock.btime;
				else if (token == "winc") lineStream >> currClock.winc;
				else if (token == "binc") lineStream >> currClock.binc;
				else if (token == "nodes") lineStream >> budgets.nodeBudget;
				else if (token == "movetime") lineStream >> movetime;
				else if (token == "ponder") ponder = true;
			}

			if (ponder)
			{
				SearchBudgets ponderBudgets;
				//completely unlimited ponder budgets, since ponder will be stopped by setting it's stop flag
				ponderBudgets.softDeadline = ponderBudgets.hardDeadline = std::nullopt;
				ponderBudgets.nodeBudget = ponderBudgets.maxDepth = 0; 
				auto search = SearchManager::beginNewSearch(gameState, ponderBudgets);
				ponderInProgress = std::make_pair(search, currClock);
			}
			else
			{
				prevClock = currClock;
				if (movetime) budgets.hardDeadline = now + std::chrono::milliseconds(movetime);
				else
				{
					calculateDeadlines(budgets, currClock, gameState);
				}
				if (!budgets.anySet()) //fallback budgets, since infinite/stoppable by user search is not yet supported
				{
					budgets.softDeadline = now + std::chrono::seconds(5);
					budgets.hardDeadline = now + std::chrono::seconds(15);
				}
				
				auto search = SearchManager::beginNewSearch(gameState, budgets);
				search->waitUntilDone();
				SearchResults results = search->getResults();
				std::cout << UCI::Serialize(results.uci) << "\n";
				std::cout << "\nbestmove " << results.bestmove.toUCI();
				if (results.ponder.isValid()) std::cout << " ponder " << results.ponder.toUCI();
				std::cout << "\n";
			}
		}
		else if (cmd == "setoption")
		{
			[&]() {
				size_t namePos = line.find("name ");
				size_t valuePos = line.find("value ");
				if (namePos == std::string::npos) { std::cout << "setoption: name not found\n"; return; }
				
				bool needsValue = true;
				std::string name, value;
				if (valuePos == std::string::npos) 
				{
					std::string tryName = line.substr(namePos + 5);
					if (tryName == "Clear Hash")
					{
						needsValue = false;
						name = tryName;
					}
					else
					{
						std::cout << "setoption: value not found\n";
						return;
					}
				}
				if (namePos > valuePos) { std::cout << "setoption: value comes before name,  this is not supported\n"; return; }

				if (name.empty()) name = line.substr(namePos + 5, valuePos - namePos - 6);
				value = line.substr(valuePos + 6);
				if (name.empty()) { std::cout << "setoption: name empty\n"; return; };
				if (value.empty() && needsValue) { std::cout << "setoption: value empty\n"; return; };

				if (name == "Clear Hash")
				{
					globals.transpositionTable.clear();
					std::cout << "info string Cleared transposition table\n";
					return;
				}
				static const std::array<std::string, 2> boolStr = { "disabled", "enabled" };
				struct ParseException : std::runtime_error { using std::runtime_error::runtime_error; };
				auto parse_bool = [&]() {
					if (value == "0" || value == "false") return false;
					if (value == "1" || value == "true") return true;
					throw ParseException("Cannot parse " + value + " as bool");
					};

				try
				{
					if (name == "Null Move Pruning")
					{
						globals.nullMovePruningAllowed = parse_bool();
						std::cout << "info string Null move pruning " << boolStr[globals.nullMovePruningAllowed] << "\n";
					}
					else if (name == "SyzygyPath")
					{
						if (!tb_init(value.c_str()) || TB_LARGEST < 3) std::cout << "info string Failed to load tablebases from path " << value << "\n";
						else std::cout << "info string Successfully loaded " << TB_LARGEST << "-man tablebases.\n";
					}
					else if (name == "Ponder")
					{
						globals.ponderAllowed = parse_bool();
						std::cout << "info string Ponder " << boolStr[globals.ponderAllowed] << "\n";
					}
					else if (name == "Move Overhead")
					{
						std::stringstream sx(value);
						if (!(sx >> globals.moveOverheadMs)) std::cout << "info string No integer found in value field.\n";
						else std::cout << "info string Move overhead set to " << globals.moveOverheadMs << " ms\n";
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
				}
				catch (const ParseException& e)
				{
					std::cout << e.what() << "\n";
				}
				}();
		}
		else if (cmd == "quit") return;
		else std::cout << "Unknown input ignored.\n";
	}
}

std::string UCI::Serialize(const std::deque<UCI_Line>& lines, bool dedupLines)
{
	std::stringstream ss, bestmove_ss, pv_ss;
	//GameState gs = gsProvided;
	std::deque<std::string> serializedLines;
	for (const auto& line : lines)
	{
		if (dedupLines)
		{
			std::lock_guard lck(mtx);
			if (seenTokens.contains(line.token)) continue;
			seenTokens.insert(line.token);
		}
		for (auto& [key, value] : line.kv)
		{
			if (key == "bestmove" || key == "ponder")
			{
				throw TraductusException("Got bestmove or ponder key in UCI line. This is unsupported, and bestmove and ponder serialization must be done on call site.");
				bestmove_ss << key << " " << std::get<Move>(value).toUCI() << " ";
				continue;
			}
			if (key != "eval" && key != "pv") ss << key << " ";
			if (key == "pv") pv_ss << "pv ";
			if (std::holds_alternative<int64_t>(value)) ss << std::get<int64_t>(value);
			else if (std::holds_alternative<std::string>(value)) ss << std::get<std::string>(value);
			else if (std::holds_alternative<Move>(value)) ss << std::get<Move>(value).toUCI();
			else if (std::holds_alternative<std::pair<Evaluation, bool>>(value))
			{
				auto p = std::get<std::pair<Evaluation, bool>>(value);
				std::optional<int> mateTurns = p.first.getMateTurns(p.second);
				if (mateTurns) ss << "score mate " << *mateTurns;
				else ss << "score cp " << int64_t(p.first.valueFor(p.second) * 100);
			}
			else if (std::holds_alternative<UCI_PV_t>(value))
			{
				const UCI_PV_t& pv = std::get<UCI_PV_t>(value);
				for (size_t i = 0; i < pv.size(); ++i)
					(key == "pv" ? pv_ss : ss) << pv[i].toUCI() << (i + 1 < pv.size() ? " " : ""); //UCI spec requires PV to be the last, so put it in other stream
			}
			else throw TraductusException("Unexpected type in UCI line");
			if (key != "pv") ss << " ";
		}

		ss << pv_ss.str();
		serializedLines.push_back(ss.str());
		ss.str("");
		pv_ss.str("");
	}

	/*
	std::string bestmove_str = bestmove_ss.str();
	if (!bestmove_str.empty()) serializedLines.push_back(bestmove_str);*/

	std::string ret;
	for (size_t i = 0; i < serializedLines.size(); ++i)
	{
		//first: clean garbage
		auto& currSerializedLine = serializedLines[i];
		while (!currSerializedLine.empty() && (currSerializedLine.back() == ' ' || currSerializedLine.back() == '\n')) currSerializedLine.pop_back();

		//no best move line or it is empty
		//if (bestmove_str.empty()) ret += "info " + currSerializedLine;
		//else 
		ret += "info " + currSerializedLine;
		if (i < serializedLines.size() - 1) ret.push_back('\n');
	}
	return ret;
}

void UCI::clearAllDedupTokens()
{
	std::lock_guard lck(mtx);
	seenTokens.clear();
}

void UCI::calculateDeadlines(SearchBudgets& out, const Clock& clock, const GameState& gs)
{
	uint64_t time = clock.wtime, inc = clock.winc;
	if (!gs.cst.whitesTurn) { time = clock.btime; inc = clock.binc; };
	if (time)
	{
		double timeSec = double(time) / 1e3;
		double incSec = double(inc) / 1e3;
		uint64_t softDeadlineNs = 1e9 * (timeSec / 10 + incSec / 2);
		uint64_t hardDeadlineNs = 1e9 * (timeSec / 4 + incSec / 2);
		auto now = std::chrono::steady_clock::now();
		out.softDeadline = now + std::chrono::nanoseconds(softDeadlineNs);
		out.hardDeadline = now + std::chrono::nanoseconds(hardDeadlineNs);
	}
}
