#pragma once
#include <deque>
#include <thread>
#include <mutex>

#include "Search.h"
#include "Move.h"
#include <memory>
#include <deque>

struct SearchManagerMessage
{
	enum
	{
		SEARCH_FINISHED,
		UCI_COMMAND,
	} type;

};

struct SearchRecord
{
	Search search;
	bool pondering = false;
	bool stopFlag = false;
	Move ponderMove;
};
class SearchManager
{
public:
	static std::shared_ptr<Search> beginNewSearch(const GameState& gs, const SearchBudgets& budgets);
private:
	static void routine();
	static inline std::mutex mtx;
	static inline std::thread worker = std::thread(&routine);
	static inline std::deque<std::shared_ptr<Search>> pendingSearches;
};