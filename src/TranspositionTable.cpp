#include "TranspositionTable.h"
#include <bit>
#include "GameState.h"

void TranspositionTable::clear()
{
	for (uint64_t i = 0; i < bucketCount; ++i) storage[i].clear();
}

void TranspositionTable::resizeToCount(uint64_t count)
{
	this->storage = std::make_unique<TranspositionTableEntry[]>(count);
	bucketCount = count;
	if (std::popcount(bucketCount) == 1 && bucketCount > 1) andmask = bucketCount - 1;
	else andmask = 0;
	clear();
}

void TranspositionTable::resizeToMemoryAllowance(uint64_t memoryAllowanceInBytes)
{
	resizeToCount(memoryAllowanceInBytes / sizeof(TranspositionTableEntry));
}

TranspositionTableEntry* TranspositionTable::get(uint64_t hash)
{
	++stats.fetchAttempts;
	uint64_t bucket = getBucketIndex(hash);
	TranspositionTableEntry* p = &storage[bucket];
	if (p->isEmpty() || p->hash32_64 != (hash >> 32) || p->hash16_32 != ((hash >> 16) & 0xFFFF) || isUnreachableEntry(*p)) return nullptr;
	++stats.fetchHits;
	return p;
}

TranspositionTableEntry* TranspositionTable::tryInsert(uint64_t hash, bool white, const TranspositionTableEntry& entry)
{
	assert(entry.depth > 0);
	uint64_t bucket = getBucketIndex(hash);
	TranspositionTableEntry& incumbent = storage[bucket];
	//Since empty is depth 0 and 0 is invalid depth, this already includes occupancy check.
	//Empty entries (depth == 0) can be safely overwritten.
	//Positions unreachable from committed game state without starting a new game can be safely evicted. These positions are:
	//where pawn or piece count is greater than committed ones 
	//that have castling rights that are not present in committed ones
	//Otherwise, priority system decides whether or not incoming entry should overwrite the incumbent one.
	++stats.insertionAttempts;
	if (incumbent.isEmpty()) stats.emptyOverwrites++;
	else if (isUnreachableEntry(incumbent)) stats.evictions.unreachable++;
	else if (incumbent.depth <= entry.depth) stats.evictions.incumbentDepth++;
	else if (incumbent.bound != TTBound::EXACT && entry.bound == TTBound::EXACT) stats.evictions.betterBound++;
	else
	{
		float evalIncumbent = incumbent.eval.valueFor(white);
		float evalIncoming = entry.eval.valueFor(white);
		if ((incumbent.bound == TTBound::LOWER && entry.bound == TTBound::LOWER && evalIncoming > evalIncumbent)
			|| (incumbent.bound == TTBound::UPPER && entry.bound == TTBound::UPPER && evalIncoming < evalIncumbent)
			) stats.evictions.betterBound++;
		else
		{
			++stats.evictions.fails;
			return nullptr;
		}
	}

	incumbent = entry;
	incumbent.hash16_32 = (hash >> 16) & 0xFFFF;
	incumbent.hash32_64 = hash >> 32;
	return &incumbent;
}

uint64_t TranspositionTable::getBucketCount() const
{
	return bucketCount;
}

TranspositionTable::Stats TranspositionTable::getStats()
{
	Stats ret = stats;
	memset(&ret.entries, 0, sizeof(ret.entries));
	for (uint64_t i = 0; i < bucketCount; ++i)
	{
		const TranspositionTableEntry& entry = storage[i];
		if (entry.isEmpty()) ret.entries.empty++;
		else if (isUnreachableEntry(entry)) ret.entries.unreachable++;
		else ret.entries.occupied++;
	}
	return ret;
}

void TranspositionTable::resetStats()
{
	stats.reset();
}

std::string replaceAll(
	std::string str,
	const std::string& from,
	const std::string& to)
{
	auto&& pos = str.find(from, size_t{});
	while (pos != std::string::npos)
	{
		str.replace(pos, from.length(), to);
		// easy to forget to add to.length()
		pos = str.find(from, pos + to.length());
	}
	return str;
}

void TranspositionTable::appendStatsToUCI(UCI_LineList& lineList, UCI_Line* hashfullOutput)
{
	Stats stats = getStats();

	if (hashfullOutput)
	{
		double hashfull = double(stats.entries.occupied) / getBucketCount() * 1000;
		hashfullOutput->kv["hashfull"] = int64_t(hashfull);
	}
	std::ostringstream oss;
	double fetchHitRate = double(stats.fetchHits) / stats.fetchAttempts * 100;
	oss << "Transposition table stats:\n"
		<< "Entries: " << stats.entries.occupied << " occupied, " << stats.entries.unreachable << " unreachable, " << stats.entries.empty << " empty, " << getBucketCount() << " total\n"
		<< "Insertions: " << stats.insertionAttempts << ", " << stats.emptyOverwrites << " empty entries overwritten\n"
		<< "Evictions: " << stats.evictions.incumbentDepth << " by higher depth, " << stats.evictions.unreachable << " unreachable positions, " << stats.evictions.betterBound << " by better bound, " << stats.evictions.fails << " failed\n"
		<< "Fetches: " << stats.fetchAttempts << ", " << stats.fetchHits << " hits (" << fetchHitRate << "%)";

	std::string str = oss.str();
	bool stop = false;

	size_t lineStart = 0;
	while (lineStart < str.length())
	{
		size_t lineEnd = str.find('\n', lineStart);
		bool stop = lineEnd == str.npos;
		lineList.emplace_back().kv["string"] = str.substr(lineStart, stop ? str.npos : lineEnd - lineStart);
		if (stop) break;
		lineStart = lineEnd + 1;
	}
}

void TranspositionTable::commitGameState(GameState& gs)
{
	committedPieceCount = std::popcount(gs.st.board.white | gs.st.board.black);
	committedPawnCount = std::popcount(gs.st.board.pawns);
	committedCastlingRights = gs.st.castlingRights.toUint();
}

bool TranspositionTable::isUnreachableEntry(const TranspositionTableEntry& entry) const
{
	return entry.pieceCount > committedPieceCount || entry.pawnCount > committedPawnCount
		|| (entry.castlingRights & ~committedCastlingRights); //this bitwise expression is nonzero only for case where entry's castling rights are less restrictive than committed ones;
}

uint64_t TranspositionTable::getBucketIndex(uint64_t hash) const
{
	if (andmask) return hash & andmask;
	return hash % bucketCount;
}

bool TranspositionTableEntry::isEmpty() const
{
	return depth == 0;
}

void TranspositionTableEntry::clear()
{
	depth = 0;
}

/*
std::string StringifyEnum(TTEvictionReason reason)
{
	switch (reason)
	{
	case TTEvictionReason::OVERWROTE_EMPTY:
		return "Overwrote empty entry";
	case TTEvictionReason::INCUMBENT_DEPTH_LESS_THAN_INCOMING:
		return "Incumbent depth less than incoming";
	case TTEvictionReason::EVICTED_UNREACHABLE_ENTRY:
		return "Evicted unreachable entry";
	case TTEvictionReason::EXACT_EVICTED_NOT_EXACT:
		return "Exact evaluation evicted not exact";
	case TTEvictionReason::EVICTION_FAILED:
		return "Eviction failed";
	case TTEvictionReason::COUNT:
		return "TTEvictionReason::Count";
	default:
		return "Unknown TTEvictionReason: " + std::to_string(size_t(reason));
	}
}
*/