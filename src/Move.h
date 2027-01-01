#pragma once
#include "enums.h"
#include <optional>
#include "Piece.h"
#include "Square.h"
#include "PreallocatedArray.h"

class GameState;
enum class MoveType
{
	MOVE_TO_SQUARE, //simple move to square and capture an enemy piece located there
	EN_PASSANT_CAPTURE, //en passant capture move. All pawn moves to en passant squares MUST have this type
	WHITE_KINGSIDE_CASTLE,
	BLACK_KINGSIDE_CASTLE,
	WHITE_QUEENSIDE_CASTLE,
	BLACK_QUEENSIDE_CASTLE,
	MOVE_AND_PROMOTE_TO_KNIGHT,
	MOVE_AND_PROMOTE_TO_BISHOP,
	MOVE_AND_PROMOTE_TO_ROOK,
	MOVE_AND_PROMOTE_TO_QUEEN,
	INVALID_MOVE, //sentinel type for empty move (NOT null move, that's another concept entirely)in sentinel-optional-like manner
};

//Describes a move attempted by the player. type describes the type of the move, square indices are ignored for castling (use hardcoded ones)
struct Move
{
	Move() = default;
	Move(Square from, Square to, MoveType type);

	__declspec(property(get = getFrom, put = setFrom)) Square from;
	__declspec(property(get = getTo, put = setTo)) Square to;
	__declspec(property(get = getType, put = setType)) MoveType type;

	//Returns a promotion target stored or nullopt if there is none. Does not check if it is legal
	std::optional<PieceType> getPromotionTarget() const;
	bool isCastlingMove() const;
	bool isMotionMove() const; //returns true if this move moves a piece from one square to another (i.e. not castling and not null moves). If this returns false, from and to squares are garbage values
	bool isPromotionMove() const;

	std::string toUCI() const;
	static Move fromUCI(const std::string& uci, GameState& gs);

	Square getFrom() const;
	Move& setFrom(Square s);
	Square getTo() const;
	Move& setTo(Square s);
	MoveType getType() const;
	Move& setType(MoveType m);

	bool isValid() const;

	bool operator==(const Move& other) const;
	bool operator<(const Move& other) const;
	static Move invalidMove();
private:
	uint16_t _from : 6, _to : 6, _type : 4; //bits 0..5 store source square index, 6..11 target square index, 12..15 type 
};

constexpr size_t MAX_LEGAL_MOVES = 218; //max moves in classical
constexpr size_t MAX_PSEUDOLEGAL_MOVES = 332; //max pseudolegal moves in classical: 9 queens*28 + 2 rooks*14 + 2 bishops*14 + 2 knights*8 + king*8
typedef PreallocatedArray<Move, MAX_LEGAL_MOVES> MoveList; //should probably fit all legal moves in classical, right?
typedef PreallocatedArray<Move, MAX_PSEUDOLEGAL_MOVES> PseudoMoveList;