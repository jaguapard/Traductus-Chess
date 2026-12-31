#include "Move.h"
#include <assert.h>
#include "TraductusException.h"
#include "GameState.h"

Move::Move(Square from, Square to, MoveType type)
{
	this->from = from;
	this->to = to;
	this->type = type;
}

std::optional<PieceType> Move::getPromotionTarget() const
{
	switch (type)
	{
	case MoveType::MOVE_AND_PROMOTE_TO_BISHOP:
		return PieceType::BISHOP;
	case MoveType::MOVE_AND_PROMOTE_TO_KNIGHT:
		return PieceType::KNIGHT;
	case MoveType::MOVE_AND_PROMOTE_TO_ROOK:
		return PieceType::ROOK;
	case MoveType::MOVE_AND_PROMOTE_TO_QUEEN:
		return PieceType::QUEEN;
	default:
		return std::nullopt;
	}
}

bool Move::isCastlingMove() const
{
	switch (type)
	{
	case MoveType::WHITE_KINGSIDE_CASTLE:
	case MoveType::BLACK_KINGSIDE_CASTLE:
	case MoveType::WHITE_QUEENSIDE_CASTLE:
	case MoveType::BLACK_QUEENSIDE_CASTLE:
		return true;
	default: 
		return false;
	}
}

bool Move::isMotionMove() const
{
	switch (type)
	{
	case MoveType::MOVE_TO_SQUARE:
	case MoveType::EN_PASSANT_CAPTURE:
	case MoveType::MOVE_AND_PROMOTE_TO_KNIGHT:
	case MoveType::MOVE_AND_PROMOTE_TO_BISHOP:
	case MoveType::MOVE_AND_PROMOTE_TO_ROOK:
	case MoveType::MOVE_AND_PROMOTE_TO_QUEEN:
		return true;
	default:
		return false;
	}
}

bool Move::isPromotionMove() const
{
	switch (type)
	{
	case MoveType::MOVE_AND_PROMOTE_TO_KNIGHT:
	case MoveType::MOVE_AND_PROMOTE_TO_BISHOP:
	case MoveType::MOVE_AND_PROMOTE_TO_ROOK:
	case MoveType::MOVE_AND_PROMOTE_TO_QUEEN:
		return true;
	default:
		return false;
	}
}

std::string Move::toUCI() const
{
	std::string ret = from.toAlgebraic() + to.toAlgebraic();
	switch (type)
	{
	case MoveType::MOVE_AND_PROMOTE_TO_KNIGHT: ret.push_back('n'); break;
	case MoveType::MOVE_AND_PROMOTE_TO_BISHOP: ret.push_back('b'); break;
	case MoveType::MOVE_AND_PROMOTE_TO_ROOK: ret.push_back('r'); break;
	case MoveType::MOVE_AND_PROMOTE_TO_QUEEN: ret.push_back('q'); break;
	case MoveType::WHITE_KINGSIDE_CASTLE: return "e1g1";
	case MoveType::BLACK_KINGSIDE_CASTLE: return "e8g8";
	case MoveType::WHITE_QUEENSIDE_CASTLE: return "e1c1";
	case MoveType::BLACK_QUEENSIDE_CASTLE: return "e8c8";
	case MoveType::INVALID_MOVE: return "0000";
	default: break;
	}
	return ret;
}

Move Move::fromUCI(const std::string& moveStr, GameState& gs)
{
	assert(moveStr.length() == 4 || moveStr.length() == 5);
	std::string src = moveStr.substr(0, 2);
	std::string dst = moveStr.substr(2, 2);

	Square srcSq(src), dstSq(dst);
	bool isCastling = gs.getPieceAt(src).type == PieceType::KING && std::abs(dstSq.x - srcSq.x) == 2;
	bool isEnpassant = gs.getPieceAt(srcSq).type == PieceType::PAWN && gs.st.enpassant == (1ull << dstSq.toIndex());
	Move move(srcSq, dstSq, MoveType::MOVE_TO_SQUARE);
	if (moveStr.length() > 4)
	{
		if (moveStr[4] == 'q') move.type = MoveType::MOVE_AND_PROMOTE_TO_QUEEN;
		else if (moveStr[4] == 'n') move.type = MoveType::MOVE_AND_PROMOTE_TO_KNIGHT;
		else if (moveStr[4] == 'r') move.type = MoveType::MOVE_AND_PROMOTE_TO_ROOK;
		else if (moveStr[4] == 'b') move.type = MoveType::MOVE_AND_PROMOTE_TO_BISHOP;
		else throw TraductusException("Unexpected symbols after UCI move not matching promotion symbols: " + moveStr.substr(4));
	}
	else if (isCastling)
	{
		if (moveStr == "e1g1") move.type = MoveType::WHITE_KINGSIDE_CASTLE;
		else if (moveStr == "e1c1") move.type = MoveType::WHITE_QUEENSIDE_CASTLE;
		else if (moveStr == "e8g8") move.type = MoveType::BLACK_KINGSIDE_CASTLE;
		else if (moveStr == "e8c8") move.type = MoveType::BLACK_QUEENSIDE_CASTLE;
		else throw TraductusException("UCI wrong castling: " + moveStr);
	}
	else if (isEnpassant) move.type = MoveType::EN_PASSANT_CAPTURE;

	return move;
}

Square Move::getFrom() const
{
	return Square(_from);
}

Move& Move::setFrom(Square s)
{
	assert(s.inBounds());
	_from = s.toIndex();
	return *this;
}

Square Move::getTo() const
{
	return Square(_to);
}

Move& Move::setTo(Square s)
{
	assert(s.inBounds());
	_to = s.toIndex();
	return *this;
}

MoveType Move::getType() const
{
	return MoveType(_type);
}

Move& Move::setType(MoveType m)
{
	_type = uint16_t(m);
	return *this;
}

bool Move::isValid() const
{
	return type != MoveType::INVALID_MOVE;
}

bool Move::operator==(const Move& other) const
{
	bool sameType = type == other.type;
	if (!isMotionMove()) return sameType; //for non-motion moves, from and to squares are garbage values
	return sameType && from == other.from && to == other.to;
}

bool Move::operator<(const Move& other) const
{
	if (_type != other._type) return _type < other._type;
	if (_from != other._from) return _from < other._from;
	return _to < other._to;
}

Move Move::invalidMove()
{
	return Move(0, 0, MoveType::INVALID_MOVE);
}