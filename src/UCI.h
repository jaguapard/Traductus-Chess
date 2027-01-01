#pragma once
#include <deque>
#include <map>
#include <variant>
#include "Move.h"
#include <unordered_set>
#include <cstdint>
#include <atomic>
#include "Evaluation.h"
#include <mutex>

typedef std::deque<Move> UCI_PV_t;
typedef std::variant<int64_t, Move, UCI_PV_t, std::pair<Evaluation, bool>, std::string> UCI_Value;
//typedef std::pair<std::string, UCI_Value> UCI_KV;

class UCI;
class GameState;
struct SearchBudgets;
struct UCI_Line
{
	friend class UCI;
	std::map<std::string, UCI_Value> kv;
	//Ordered sequence of keys and values. Can't use maps, since duplicate keys are allowed (like many strings)
	//std::deque<UCI_KV> kvs;

	//UCI_Line& set(const std::string& key, )
private:
	static inline std::atomic_uint64_t lastToken = 0; //to avoid printing same lines multiple times during searches. 
	uint64_t token = lastToken++;
};

typedef std::deque<UCI_Line> UCI_LineList;
class UCI
{
public:
	void enter(); //enters the engine into UCI mode, processing commands. This mode cannot be exited once entered

	static std::string Serialize(const std::deque<UCI_Line>& lines, bool dedupLines = true);
	static void clearAllDedupTokens();
private:
	static inline std::unordered_set<uint64_t> seenTokens;
	static inline std::mutex mtx;
	struct Clock
	{
		uint64_t wtime = 0, btime = 0, winc = 0, binc = 0;
	};
	void calculateDeadlines(SearchBudgets& out, const Clock& clock, const GameState& gs);
};