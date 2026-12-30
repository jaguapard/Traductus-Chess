#pragma once
#include "Move.h"
#include <memory>
#include "FEN_Codec.h"
#include "UCI_Codec.h"
#include "Evaluation.h"
#include "UCI.h"

enum class TTBound : uint8_t
{
	LOWER,
	UPPER,
	EXACT
};

class TranspositionTable;
struct TranspositionTableEntry
{
	friend class TranspositionTable;
	uint8_t depth = 0;
	TTBound bound;
	uint16_t pieceCount : 6, pawnCount : 5, castlingRights : 4;
	Evaluation eval;
	Move bestMove = Move::invalidMove();
	//uint16_t plyIndex;

	bool isEmpty() const;
	void clear(); //mark this entry as empty
private:
	uint16_t hash16_32; //The idea was to reduce memory footprint by only storing upper half of hash. It's not that bad, since lower part is still used for bucket index. However, that caused occasional collisions with engine failing due to illegal moves roughly once in 150-200 lightning games. On deeper games with more TT probes and inserts, that can be much more. Thus, for now, extra 16 bits are also saved. It's redundant, since one byte is enough for full 64-bit key recovery for 16777216 (2^24) buckets, but padding eliminates the advantage. May increase hash size in the future to >64 bits and follow similar partial preservation method. If properly aligned, this should still result in 16 byte entries. 
	uint32_t hash32_64;
};

class GameState;
class TranspositionTable
{
public:
	struct Stats;
	void clear(); //removes all entries from the table. Does not change it's size
	void resizeToCount(uint64_t count); //removes all entries from the table and changes it's element count to input argument
	void resizeToMemoryAllowance(uint64_t memoryAllowanceInBytes); //removes all entries from the table and changes it's element count to occupy no more than input bytes

	TranspositionTableEntry* get(uint64_t hash); //returns a pointer to the element with the specified hash if it exists or nullptr otherwise. 
	TranspositionTableEntry* tryInsert(uint64_t hash, bool white, const TranspositionTableEntry& entry); //returns a pointer to the table entry if insertion was successfull or nullptr otherwise. The insertion can fail if incoming entry fails to evict incumbent entry at that bucket.

	uint64_t getBucketCount() const;

	//Returns this table's stats. If reset is true, will also reset them (this is usually useful, since stats are printed once per search)
	Stats getStats();
	void resetStats();

	//append the stats for the table to UCI codec as info lines. Appends hashfull value to hashfullOutput if it is not null
	void appendStatsToUCI(UCI_LineList& lineList, UCI_Line* hashfullOutput = nullptr);
	
	//Remember given game state as final (non-rollbackable). This should be called after each move commited to the game state and is used for cleaning the table from unreachable positions.
	void commitGameState(GameState& gs);
	bool isUnreachableEntry(const TranspositionTableEntry& entry) const; //returns true if the entry is unreachable from the last committed game state

	uint64_t getBucketIndex(uint64_t hash) const;
	struct Stats
	{
		uint64_t insertionAttempts, emptyOverwrites, fetchAttempts, fetchHits;
		struct 
		{
			uint64_t incumbentDepth, unreachable, betterBound, fails;
		} evictions;

		struct {
			uint64_t empty, occupied, unreachable;
		} entries; //WARNING: these stats are not updated in real-time and thus should not be counted on

		void reset()
		{
			static_assert(std::is_trivially_copyable_v<Stats>);
			memset(this, 0, sizeof(*this));
		}

		Stats()
		{
			reset();
		}
	};
private:
	std::unique_ptr<TranspositionTableEntry[]> storage;
	uint64_t bucketCount = 0, andmask = 0;
	uint32_t committedPawnCount, committedPieceCount;
	uint32_t committedCastlingRights;

	Stats stats;
};