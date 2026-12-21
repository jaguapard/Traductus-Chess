#pragma once
#include "Move.h"
#include "UCI_Codec.h"
#include "PreallocatedArray.h"
#include "PV.h"
#include "Evaluation.h"
#include <chrono>

struct SearchParams
{
	//in plies. 0 means no depth limit
	uint32_t maxDepth = 0;
	//Soft and hard deadlines in nanoseconds since SDL initialization (SDL_GetTicksNS).
	//nullopt means no time deadline.
	//Stops deeping when expected search end time is greater than soft deadline. However, if an iteration takes longer than expected, it is allowed to continue until it's done, unless it also breaches the hard deadline.
	//Hard deadline is the absolute limit, forcibly ending the search and returning last valid iteration once broken.
	std::optional<std::chrono::steady_clock::time_point> softDeadline, hardDeadline;

	//Maximum nodes that are allowed to be searched. 0 means no node limit.
	uint64_t nodeBudget = 0;
};

struct SearchReturn
{
	UCI_Codec uci;
};

class GameState;
struct DerivedData;

typedef PreallocatedArray<Move, 64> PV_array;
class Search
{
public:
	Search(GameState& gameState);
	SearchReturn findBestMove(const SearchParams& params);
private:
	struct SearchReturnChild
	{
		Evaluation eval;
		Move bestMove;
		PV pv;
	};

	//forcibly interrupts the search if it is over budgets
	void checkBudgets();
	Evaluation evaluateCurrentPosition(const DerivedData* dd);
	SearchReturnChild findBestMoveInner(int currentDepth, int remainingDepth, float alpha, float beta);
	Evaluation quiescence(int currentDepth, int remainingDepth, float alpha, float beta);

	std::optional<Evaluation> evaluateIfTerminal(int currentDepth, const DerivedData* dd);
	//Attempts to probe endgame tablebases and populate input argument with the probe result. 
	//Returns true on successfull probe. If probe fails (no endgame tablebases or position does not fit their requirements), nothing is modified and function returns false
	//rootNode should only be true for the search's root node
	bool probeEndgameTablebases(SearchReturnChild& out, bool rootNode, int currDepth);
	GameState& gs;
	SearchParams params;

	uint64_t nodesSearched, qnodes, tbHits;
	bool firstChildFlagTaken;
	int seldepth, baseDepth;
	//UCI_Codec ucified;
};