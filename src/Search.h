#pragma once
#include "Move.h"
#include "UCI.h"
#include "PreallocatedArray.h"
#include "PV.h"
#include "Evaluation.h"
#include <chrono>
#include "GameState.h"
#include <mutex>

class GameState;
struct DerivedData;
struct TranspositionTableEntry;

typedef PreallocatedArray<Move, 64> PV_array;

struct SearchBudgets
{
	//in plies. 0 means no depth limit (except hardcoded 255 plies)
	uint32_t maxDepth = 0;
	//nullopt means no time deadline.
	//Stops deeping when expected search end time is greater than soft deadline. However, if an iteration takes longer than expected, it is allowed to continue until it's done, unless it also breaches the hard deadline.
	//Hard deadline is the absolute limit, forcibly ending the search and returning last valid iteration once broken.
	std::optional<std::chrono::steady_clock::time_point> softDeadline, hardDeadline;

	//Maximum nodes that are allowed to be searched. 0 means no node limit.
	uint64_t nodeBudget = 0;

	//returns true if at least one limiting condition is set or false otherwise
	bool anySet() const;
};

struct SearchResults
{
	std::deque<UCI_Line> uci;
	Move bestmove = Move::invalidMove();
	Move ponder = Move::invalidMove();
	bool finished = false;
};

class Search
{
public:
	void findBestMove();

	std::atomic_bool stopFlag = false; //forcibly interrupts the search when set to true
	GameState gs;

	SearchBudgets getBudgets() const;
	SearchResults getResults() const;
	void waitUntilDone() const;
	void setBudgets(SearchBudgets budgets);
private:
	//the search budgets may be changed by other thread (while pondering for instance), thus, all accesses to it need to go through the mutex. Ugly name to discourage use without that. Use getBudgets/setBudgets instead, that is mutex protected automatically
	SearchBudgets __budgetsDontAccessWithoutMutexLock;
	SearchResults __resultsUseMeWithMutex;
	mutable std::recursive_mutex budgetsMtx, resultsMtx;

	struct SearchReturnChild
	{
		Evaluation eval;
		Move bestMove = Move::invalidMove();
		PV pv;
	};

	struct MoveInfo
	{
		enum Order
		{
			TT_MOVE,
			PROMOTIONS,
			CHECKS,
			CAPTURES,
			OTHER,
		};

		Move move;
		Order order;
		float value; //value comparable only within same order type

		bool operator<(const MoveInfo& other) const
		{
			if (order != other.order) return order < other.order;
			return value > other.value; //yes, greater, since we want better valued moves sorted first. Yes, we can override the sort pred, but nah
		}
	};

	PreallocatedArray<MoveInfo, MAX_LEGAL_MOVES> orderMoves(const MoveList& legalMoves, const TranspositionTableEntry* ttHit, bool searchTeam);

	//forcibly interrupts the search if it is over budgets
	void checkBudgets();
	Evaluation evaluateCurrentPosition(const DerivedData* dd);
	Evaluation HCE(const DerivedData* dd);
	SearchReturnChild findBestMoveInner(int currentDepth, int remainingDepth, float alpha, float beta);
	Evaluation quiescence(int currentDepth, int remainingDepth, float alpha, float beta);

	std::optional<Evaluation> evaluateIfTerminal(int currentDepth, const DerivedData* dd);
	//Attempts to probe endgame tablebases and populate input argument with the probe result. 
	//Returns true on successfull probe. If probe fails (no endgame tablebases or position does not fit their requirements), nothing is modified and function returns false
	//rootNode should only be true for the search's root node
	bool probeEndgameTablebases(SearchReturnChild& out, bool rootNode, int currDepth);

	uint64_t nodesSearched, qnodes, tbHits;
	bool firstChildFlagTaken;
	int seldepth, baseDepth;
};