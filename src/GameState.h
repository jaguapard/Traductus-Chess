#pragma once
#include <array>
#include <string>
#include "Piece.h"
#include "Move.h"
#include <vector>
#include <optional>
#include <assert.h>
#include <chrono>
#include <map>
#include <unordered_map>
#include "PreallocatedArray.h"
#include "FEN_Codec.h"

#include "Board.h"
#include "DerivedData.h"

struct StateStackEntry
{
	CastlingRights castlingRights;
	bool whitesTurn;
	uint64_t enpassant;
	uint32_t halfmoves, fullmoves;
	Board board;

	bool operator==(const StateStackEntry& rhs) const
	{
		return whitesTurn == rhs.whitesTurn && castlingRights == rhs.castlingRights && board == rhs.board && enpassant == rhs.enpassant;
	}
};

struct MoveResult
{
	bool applied;
	MoveCheckStatus checkStatus;
	uint32_t plyIndex;
};

struct CastlingSquares
{
	Square kingStart, kingEnd, rookStart, rookEnd;
	CastlingSquares(MoveType type);
};

class GameState
{
public:
	GameState();
	uint64_t hash();
public:
	uint32_t getRepetitionCount();
	uint32_t getRollbackIndex() const; //returns the index that can be used to roll back to current state
	PreallocatedArray<StateStackEntry, 10240> stateStack;

	__declspec(property(get = getTopStateStackEntry)) StateStackEntry& st;
	__declspec(property(get = getConstTopStateStackEntry)) const StateStackEntry& cst;
	__declspec(property(get = getCurrentTurnTeam)) Team currTurnTeam;

	Team getCurrentTurnTeam();
	StateStackEntry& getTopStateStackEntry();
	const StateStackEntry& getConstTopStateStackEntry() const;
	std::optional<GameStatus> gameStatus = GameStatus::ONGOING;

	Piece getPieceAt(Square s) const;

	//Sets the game's termination status based on it's current position (if useDD is null) or using existing derived data (if it is not null)
	//The latter case is useful when the status needs to be updated while the current game state's data is already available
	//(i.e. reusing the DD after generating legal moves)
	void updateStatus(const DerivedData* useDD = nullptr);

	bool isEnPassantMove(const Move move);

	static GameState fromFEN(const std::string& fen);
	std::string toFEN();
	static GameState newGame();
	void reset();

	MoveResult tryCommitMove(const Move& move); //Applies and commits the move if it is legal 
	//Applies the move without validation. If rememberPosition is false, the resulting position will not be remembered for the purposes of 3-fold repetition rule.
	//Returns the ply index of the move made (1 on first white's move in the start of the game, increments by one for each ply)
	//This index is the same as state stack index of the position after the move is applied
	uint32_t makeMove(const Move& move, bool rememberPosition = true);

	uint32_t makeNullMove();

	//Makes a move on the board without legality checking. Supports only motion and promotion moves.
	//Does not advance the game state, does not adjust castling rights or en passant squares,
	//only returns the modified board. This is useful for move legality checking
	Board makeMoveBoardMotionOnly(const Move& move);

	//Make this move without validation and commit it. Commited moves are considered final and rolling them back is not supported.
	uint32_t commitMove(const Move& move);

	std::string moveToAlgebraicNotation(Move move);

	//rolls back the state. Param controls how much rollbacks are made:
	//negative: rolls back last abs(param) plies
	//positive: rolls back to ply number param (game starts at ply 1)
	//zero is invalid and throws an exception
	void rollback(int param = -1);

	bool isTeamToMoveInCheck();
	bool isInsufficientMaterial();
private:
	//increments counters and pushes a new entry on state stack
	void movePreamble();
};