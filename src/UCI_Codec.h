#pragma once
#include <optional>
#include <vector>
#include "Move.h"
#include <atomic>

class GameState;
struct UCI_InfoLine
{
	friend class UCI_Printer;
	std::optional<uint64_t> time, depth, seldepth, multipv, nodes, nps, hashfull, tbhits, qnodes;
	std::optional<int64_t> cp, mate;
	std::optional<std::array<uint64_t, 3>> wdl;
	std::vector<Move> pv;
	std::string string;

	UCI_InfoLine() = default;
	//deserializes data from UCI string s using game state gs. If gs is null, then some options will be unavailable (such as deserializing principial variations)
	UCI_InfoLine(const std::string& s, const GameState* gs = nullptr);
	std::string toString() const;

private:
	static inline std::atomic_uint64_t lastToken = 0;
	uint64_t token = lastToken++;
};
class UCI_Codec
{
public:
	std::vector<UCI_InfoLine> infoLines;
	std::optional<Move> bestmove, ponder;
	UCI_Codec() = default;
	//deserializes data from UCI string s using game state gs. If gs is null, then some options will be unavailable (such as deserializing principial variations)
	UCI_Codec(const std::string& s, const GameState* gs = nullptr);
	std::string toString() const;
private:
};