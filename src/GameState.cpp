#include "GameState.h"
#include <sstream>
#include <assert.h>
#include <unordered_map>
#include <SDL3/SDL.h>
#include <tbprobe.h>
#include "globals.h"
#include "TraductusException.h"
#include <unordered_set>
#include <set>
#include <algorithm>
#include "UCI_Codec.h"

#pragma warning(push)
#pragma warning(disable : 6262) //"This function uses X bytes of stack, consider moving to heap"

GameState::GameState()
{
	this->stateStack.push_back({});
	//this->stateStack.reserve(1024);
}

//accepts only uint64_t values, fails to compile if they aren't uint64 (doesn't convert them automatically)
template<typename... Ts>
	requires (std::same_as<Ts,uint64_t> && ...)
uint64_t MurmurHash64A(Ts... values)
{
	constexpr uint64_t m = 0xc6a4a7935bd1e995ULL;
	uint64_t h = 0x9e3779b97f4a7c15ULL ^ (m * (sizeof...(values) * sizeof(uint64_t)));
	auto add = [&h](uint64_t k) noexcept {
		k *= m;
		k ^= k >> 47;
		k *= m;

		h ^= k;
		h *= m;
	};
	(add(values), ...);

	h ^= h >> 47;
	h *= m;
	h ^= h >> 47;

	return h;
}
uint64_t GameState::hash()
{
	uint64_t extra = st.castlingRights.toUint();
	extra |= uint64_t(st.whitesTurn) << 4;
	extra |= std::min<uint64_t>(getRepetitionCount(), 3) << 5;
	//assert(st.enpassant & 0xFF == 0); //IDK why this assert fails, reads off garbage entry OOB of state stack. Engine itself works properly. MSVC bug?
	extra |= st.enpassant; //en passant can only ever occur at 3rd and 6th ranks, so there're a lot of unused bits which we can use
	return MurmurHash64A(st.board.white, st.board.black, st.board.kings, st.board.queens, st.board.rooks, st.board.bishops, st.board.knights, st.board.pawns, extra);
}

uint32_t GameState::getRepetitionCount()
{
	uint32_t repetitions = 0;
	if (st.halfmoves > 0)
	{
		for (int i = this->stateStack.size() - 1; i >= 0; i -= 2)
		{
			//if (this->stateStack[i].halfmoves == 0) break;
			if (this->stateStack[i] == st) ++repetitions;
			if (repetitions >= 3) return repetitions;
		}
	}
	return repetitions;
}

uint32_t GameState::getRollbackIndex() const
{
	return stateStack.size();
}

GameState GameState::newGame()
{
	return fromFEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

Team GameState::getCurrentTurnTeam()
{
	if (st.whitesTurn) return Team::WHITE;
	return Team::BLACK;
}

StateStackEntry& GameState::getTopStateStackEntry()
{
	return stateStack.back();
}
const StateStackEntry& GameState::getConstTopStateStackEntry() const
{
	return stateStack.back();
}

Piece GameState::getPieceAt(Square s) const
{
	using enum TeamedPieceType;
	assert(s.inBounds());
	uint64_t bit = 1ull << s.toIndex();
	const StateStackEntry& top = this->stateStack.back();
	if (bit & top.board.white & top.board.kings) return WHITE_KING;
	if (bit & top.board.white & top.board.queens) return WHITE_QUEEN;
	if (bit & top.board.white & top.board.rooks) return WHITE_ROOK;
	if (bit & top.board.white & top.board.bishops) return WHITE_BISHOP;
	if (bit & top.board.white & top.board.knights) return WHITE_KNIGHT;
	if (bit & top.board.white & top.board.pawns) return WHITE_PAWN;
	if (bit & top.board.black & top.board.kings) return BLACK_KING;
	if (bit & top.board.black & top.board.queens) return BLACK_QUEEN;
	if (bit & top.board.black & top.board.rooks) return BLACK_ROOK;
	if (bit & top.board.black & top.board.bishops) return BLACK_BISHOP;
	if (bit & top.board.black & top.board.knights) return BLACK_KNIGHT;
	if (bit & top.board.black & top.board.pawns) return BLACK_PAWN;
	return EMPTY;
}

void GameState::updateStatus(const DerivedData* useDD)
{
	//Team nextTeamToMove = st.whitesTurn ? Team::WHITE : Team::BLACK;
	const DerivedData* dd = useDD;
	if (!useDD)
	{
		DerivedData* generated = (DerivedData*)alloca(sizeof(DerivedData));
		*generated = DerivedData(*this);
		dd = generated;
	}
	bool kingChecked = isTeamToMoveInCheck();

	using enum GameStatus;
	this->gameStatus = [&]() {
		if (!dd->hasAnyLegalMoves)
		{
			if (kingChecked) return st.whitesTurn ? BLACK_WON_BY_CHECKMATE : WHITE_WON_BY_CHECKMATE;
			return DRAW_STALEMATE;
		}
		if (st.halfmoves >= 100) return DRAW_FIFTY_MOVE_RULE;
		if (getRepetitionCount() >= 3) return DRAW_THREEFOLD_REPETITION;
		if (isInsufficientMaterial()) return DRAW_INSUFFICIENT_MATERIAL;
		return GameStatus::ONGOING;
		}();
}

bool GameState::isEnPassantMove(const Move move)
{
	//Pawns can only move, so motion check is not needed
	return (st.board.pawns & (1ull << move.from.toIndex())) && st.enpassant == (1ull << move.to.toIndex());
}

void GameState::reset()
{
	*this = newGame();
}

MoveResult GameState::tryCommitMove(const Move& move)
{
	DerivedData dd(*this);
	MoveResult ret;
	ret.applied = false;
	ret.checkStatus = MoveCheckStatus::ILLEGAL_REASON_NOT_SPECIFIED;
	if (dd.legalMoves.find(move))
	{
		ret.applied = true;
		ret.plyIndex = this->commitMove(move);
		ret.checkStatus = MoveCheckStatus::LEGAL;
	}
	return ret;
}

uint32_t GameState::makeMove(const Move& move, bool rememberPosition)
{
	assert(move.isValid());
	movePreamble();
	using enum MoveType;
	bool eraseEnpassant = true;
	assert(!(move.type == EN_PASSANT_CAPTURE && st.enpassant != (1ull << move.to.toIndex()))); //assert correctness of en passant moves, they must move to the en passant square, even though that data is redundant!
	assert(!(st.enpassant == (1ull << move.to.toIndex()) && getPieceAt(move.from).type == PieceType::PAWN && move.type != EN_PASSANT_CAPTURE)); //assert that pawn moves to en passant square are en passant type
	if (move.isCastlingMove())
	{
		CastlingSquares cs(move.type);
		st.board.movePiece(cs.kingStart.toIndex(), cs.kingEnd.toIndex());
		st.board.movePiece(cs.rookStart.toIndex(), cs.rookEnd.toIndex());
		if (move.type == MoveType::WHITE_KINGSIDE_CASTLE) {st.castlingRights.whiteKingside = false; st.castlingRights.whiteQueenside = false; }
		else if (move.type == MoveType::BLACK_KINGSIDE_CASTLE) { st.castlingRights.blackKingside = false; st.castlingRights.blackQueenside = false; }
		else if (move.type == MoveType::WHITE_QUEENSIDE_CASTLE) { st.castlingRights.whiteKingside = false; st.castlingRights.whiteQueenside = false; }
		else if (move.type == MoveType::BLACK_QUEENSIDE_CASTLE) { st.castlingRights.blackKingside = false; st.castlingRights.blackQueenside = false; }
	}
	else
	{
		uint64_t srcBit = 1ull << move.from.toIndex();
		uint64_t dstBit = 1ull << move.to.toIndex();
		//a piece was captured or pawn was moved, reset halfmove clock
		if ((dstBit & (st.board.black | st.board.white)) || (srcBit & st.board.pawns)) st.halfmoves = 0;

		if (st.board.rooks & (srcBit | dstBit)) //if rook moves or captured, remove corresponding castling rights 
		{
			if (move.from == Square(0, 0) || move.to == Square(0, 0)) st.castlingRights.blackQueenside = false;
			if (move.from == Square(7, 0) || move.to == Square(7, 0)) st.castlingRights.blackKingside = false;
			if (move.from == Square(0, 7) || move.to == Square(0, 7)) st.castlingRights.whiteQueenside = false;
			if (move.from == Square(7, 7) || move.to == Square(7, 7)) st.castlingRights.whiteKingside = false;
		}
		if (srcBit & st.board.kings & st.board.white) st.castlingRights.whiteKingside = st.castlingRights.whiteQueenside = false;
		if (srcBit & st.board.kings & st.board.black) st.castlingRights.blackKingside = st.castlingRights.blackQueenside = false;

		auto promotionTarget = move.getPromotionTarget();
		if (!promotionTarget)
		{
			if (st.board.pawns & srcBit)
			{
				int forwardForMovingPawn = move.to.y > move.from.y ? 1 : -1;
				if (abs(move.to.y - move.from.y) == 2)
				{
					st.enpassant = 1ull << Square(move.from.x, move.from.y + forwardForMovingPawn).toIndex();
					eraseEnpassant = false;
				}
				else if (dstBit == st.enpassant)
				{
					Square enpassantCapturedSq = Square(move.to.x, move.to.y - forwardForMovingPawn);
					st.board.removePiece(enpassantCapturedSq.toIndex());
				}
			}
			st.board.movePiece(move.from.toIndex(), move.to.toIndex());	
		}
		else
		{
			st.board.movePiece(move.from.toIndex(), move.to.toIndex());
			st.board.pawns &= ~dstBit;

			if (*promotionTarget == PieceType::QUEEN) st.board.queens |= dstBit;
			else if (*promotionTarget == PieceType::ROOK) st.board.rooks |= dstBit;
			else if (*promotionTarget == PieceType::BISHOP) st.board.bishops |= dstBit;
			else if (*promotionTarget == PieceType::KNIGHT) st.board.knights |= dstBit;
		}
	}

	if (eraseEnpassant) st.enpassant = 0;
	//sadly, we can't put the check of game status here, since it creates infinite recursion of getting legal moves. 
	//Thus, gameStatus is made optional that will explode on unwrapping, forcing callers to update game status
	this->gameStatus = std::nullopt;
	
	//if (rememberPosition) this->seenPositions[st.board]++;
	return this->stateStack.size() - 1;
}

uint32_t GameState::makeNullMove()
{
	movePreamble();
	st.enpassant = 0;
	return this->stateStack.size() - 1;
}

Board GameState::makeMoveBoardMotionOnly(const Move& move)
{
	assert(move.isValid());
	using enum MoveType;
	assert(move.isMotionMove());
	assert(!(move.type == EN_PASSANT_CAPTURE && st.enpassant != (1ull << move.to.toIndex()))); //assert correctness of en passant moves, they must move to the en passant square, even though that data is redundant!
	assert(!(st.enpassant == (1ull << move.to.toIndex()) && getPieceAt(move.from).type == PieceType::PAWN && move.type != EN_PASSANT_CAPTURE)); //assert that pawn moves to en passant square are en passant type
	Board b = st.board;
	auto promotionTarget = move.getPromotionTarget();
	uint64_t srcBit = 1ull << move.from.toIndex();
	uint64_t dstBit = 1ull << move.to.toIndex();
	if (!promotionTarget)
	{
		if (b.pawns & srcBit)
		{
			int forwardForMovingPawn = move.to.y > move.from.y ? 1 : -1;
			if (dstBit == st.enpassant) //dstBit can never be zero, thus, no need to check if en passant square is zero (it's a one-hot bit, not index)
			{
				Square enpassantCapturedSq = Square(move.to.x, move.to.y - forwardForMovingPawn);
				b.removePiece(enpassantCapturedSq.toIndex());
			}
		}
		b.movePiece(move.from.toIndex(), move.to.toIndex());
	}
	else
	{
		bool whitePawn = b.white & srcBit;
		b.removePieces(srcBit | dstBit);
		if (*promotionTarget == PieceType::QUEEN) b.queens |= dstBit;
		else if (*promotionTarget == PieceType::ROOK) b.rooks |= dstBit;
		else if (*promotionTarget == PieceType::BISHOP) b.bishops |= dstBit;
		else if (*promotionTarget == PieceType::KNIGHT) b.knights |= dstBit;
		if (whitePawn) b.white |= dstBit;
		else b.black |= dstBit;
	}
	return b;
}

uint32_t GameState::commitMove(const Move& move)
{
	auto r = this->makeMove(move);
	globals.transpositionTable.commitGameState(*this);
	return r;
}

std::string GameState::moveToAlgebraicNotation(Move move)
{
	using enum MoveType;
	using enum PieceType;
	using enum GameStatus;
	if (move.type == WHITE_KINGSIDE_CASTLE || move.type == BLACK_KINGSIDE_CASTLE) return "O-O";
	if (move.type == WHITE_QUEENSIDE_CASTLE || move.type == BLACK_QUEENSIDE_CASTLE) return "O-O-O";

	std::string s;
	Piece movingPiece = getPieceAt(move.from);
	switch (movingPiece.type)
	{
	case PAWN: break;
	case KNIGHT: s = "N"; break;
	case BISHOP: s = "B"; break;
	case ROOK: s = "R"; break;
	case QUEEN: s = "Q"; break;
	case KING: s = "K"; break;
	default: s = "(empty)"; break;
	}

	DerivedData dd(*this);
	std::map<char, int> fittingRankCounts, fittingFileCounts;
	int fittingSquaresCount = 0;

	if (movingPiece.type != PAWN)
	{
		for (auto& sq : Square::all_inBounds())
		{
			Move m = { sq,move.to,MOVE_TO_SQUARE };
			if (getPieceAt(sq).teamedType == movingPiece.teamedType && dd.legalMoves.find(m))
			{
				std::string a = sq.toAlgebraic();
				fittingFileCounts[a[0]]++;
				fittingRankCounts[a[1]]++;
				fittingSquaresCount++;
			}
		}

		if (fittingSquaresCount > 1)
		{
			std::string a = move.from.toAlgebraic();
			for (auto& it : fittingFileCounts) if (it.first == a[0] && it.second == 1) { s.push_back(it.first); goto disambiguated; };
			for (auto& it : fittingRankCounts) if (it.first == a[1] && it.second == 1) { s.push_back(it.first); goto disambiguated; };
			s += a;
		}
	}

disambiguated:
	Piece dstPiece = getPieceAt(move.to);
	bool capture = dstPiece.type != EMPTY || move.type == MoveType::EN_PASSANT_CAPTURE;
	if (capture)
	{
		if (movingPiece.type == PAWN) s.push_back(move.from.toAlgebraic()[0]); //file of the capturing pawn
		s.push_back('x');
	}

	s += move.to.toAlgebraic();
	auto promotion = move.getPromotionTarget();
	if (promotion)
	{
		switch (promotion.value())
		{
		case QUEEN: s += "=Q"; break;
		case ROOK: s += "=R"; break;
		case BISHOP: s += "=B"; break;
		case KNIGHT: s += "=N"; break;
		default: break;
		}
	}

	this->makeMove(move, false);
	dd = DerivedData(*this);
	this->updateStatus();
	bool check = st.whitesTurn ? dd.white.checkers : dd.black.checkers;
	bool checkmate = *this->gameStatus == BLACK_WON_BY_CHECKMATE || *this->gameStatus == WHITE_WON_BY_CHECKMATE;
	this->rollback();
	this->gameStatus = std::nullopt;

	if (checkmate) s.push_back('#');
	else if (check) s.push_back('+');
	return s;
}

void GameState::rollback(int param)
{
	assert(this->stateStack.size() > 0);
	assert(param != 0);
	assert((param > 0 && this->stateStack.size() >= param) || (param < 0 && this->stateStack.size() > -param));
	this->gameStatus = std::nullopt;

	if (param == 0) throw TraductusException("GameState: Zero rollback attempt");
	if (param > 0) this->stateStack.resize(param);
	else this->stateStack.resize(this->stateStack.size() + param);
}

bool GameState::isTeamToMoveInCheck()
{
	uint64_t kingInd = std::countr_zero(st.board.kings & (st.whitesTurn ? st.board.white : st.board.black));
	return isSquareAttacked(kingInd, st.whitesTurn, st.board);
}

bool GameState::isInsufficientMaterial()
{
	/*
	* https://www.reddit.com/r/chess/comments/se89db/a_writeup_on_definitions_of_insufficient_material/
	The Lichess implementation is as follows:
	A king + any(pawn, rook, queen) is sufficient.
	A king and more than one other type of piece is sufficient (e.g. knight + bishop).
	A king and two (or more) knights is sufficient.
	King + knight against king + any(rook, bishop, knight, pawn) is sufficient.
	King + bishop against king + any(knight, pawn) is sufficient.
	King + bishop(s) is also sufficient if there's bishops on opposite colours (even king + bishop against king + bishop).
	Otherwise, it's insufficient mating material.
	This approach can give timeout wins (deem the material sufficient) even if there's no series of legal moves leading to mate (example).
	*/

	if (st.board.queens | st.board.rooks | st.board.pawns) return false;
	int whiteKnights = std::popcount(st.board.white & st.board.knights);
	int blackKnights = std::popcount(st.board.black & st.board.knights);
	int whiteBishops = std::popcount(st.board.white & st.board.bishops);
	int blackBishops = std::popcount(st.board.black & st.board.bishops);
	int totalKnights = whiteKnights + blackKnights;
	int totalBishops = whiteBishops + blackBishops;

	// King vs king.
	if (totalKnights == 0 && totalBishops == 0) return true;

	// King + single knight vs king.
	if (totalKnights == 1 && totalBishops == 0) return true;

	// Any knights alongside other material can potentially participate in checkmate.
	if (totalKnights > 0) return false;

	// From here onwards, only bishops and kings remain.
	uint64_t lightBishops = st.board.bishops & globals.lightSquares;
	uint64_t darkBishops = st.board.bishops & globals.darkSquares;

	// If all bishops occupy the same square color, checkmate is impossible.
	if (!lightBishops || !darkBishops) return true;
	return false;
}

void GameState::movePreamble()
{
	assert(std::popcount(st.board.kings) == 2);
	this->stateStack.push_back(st);
	this->st.halfmoves++;
	this->st.whitesTurn = !this->st.whitesTurn;
	this->st.fullmoves += this->st.whitesTurn;
}

GameState GameState::fromFEN(const std::string& s)
{
	GameState ret;
	FEN_Codec codec(s);
	ret.st.whitesTurn = codec.whitesTurn;
	ret.st.castlingRights = codec.castlingRights;
	ret.st.halfmoves = codec.halfmoves;
	ret.st.fullmoves = codec.fullmoves;
	ret.st.enpassant = codec.enpassant ? (1ull << codec.enpassant->toIndex()) : 0;

	for (int i = 0; i < 64; ++i)
	{
		uint64_t bit = 1ull << i;
		switch (codec.board[i].teamedType)
		{
		case TeamedPieceType::WHITE_KING: ret.st.board.white |= bit; ret.st.board.kings |= bit; break;
		case TeamedPieceType::WHITE_QUEEN: ret.st.board.white |= bit; ret.st.board.queens |= bit; break;
		case TeamedPieceType::WHITE_ROOK: ret.st.board.white |= bit; ret.st.board.rooks |= bit; break;
		case TeamedPieceType::WHITE_BISHOP: ret.st.board.white |= bit; ret.st.board.bishops |= bit; break;
		case TeamedPieceType::WHITE_KNIGHT: ret.st.board.white |= bit; ret.st.board.knights |= bit; break;
		case TeamedPieceType::WHITE_PAWN: ret.st.board.white |= bit; ret.st.board.pawns |= bit; break;
		case TeamedPieceType::BLACK_KING: ret.st.board.black |= bit; ret.st.board.kings |= bit; break;
		case TeamedPieceType::BLACK_QUEEN: ret.st.board.black |= bit; ret.st.board.queens |= bit; break;
		case TeamedPieceType::BLACK_ROOK: ret.st.board.black |= bit; ret.st.board.rooks |= bit; break;
		case TeamedPieceType::BLACK_BISHOP: ret.st.board.black |= bit; ret.st.board.bishops |= bit; break;
		case TeamedPieceType::BLACK_KNIGHT: ret.st.board.black |= bit; ret.st.board.knights |= bit; break;
		case TeamedPieceType::BLACK_PAWN: ret.st.board.black |= bit; ret.st.board.pawns |= bit; break;
		case TeamedPieceType::EMPTY: break;
		default: throw TraductusException((std::stringstream() << "Unknown teamed piece type: " << int(codec.board[i].teamedType) << " at index " << i).str());
		}
	}
	ret.updateStatus();
	return ret;
}

std::string GameState::toFEN()
{
	FEN_Codec codec;
	codec.whitesTurn = st.whitesTurn;
	codec.castlingRights = st.castlingRights;
	codec.halfmoves = st.halfmoves;
	codec.fullmoves = st.fullmoves;
	if (st.enpassant) codec.enpassant = Square(std::countr_zero(st.enpassant));
	
	using enum TeamedPieceType;
	for (int i = 0; i < 64; ++i)
	{
		uint64_t bit = 1ull << i;
		Piece& dst = codec.board[i];
		if (bit & st.board.white)
		{
			if (bit & st.board.kings) dst = WHITE_KING;
			if (bit & st.board.queens) dst = WHITE_QUEEN;
			if (bit & st.board.rooks) dst = WHITE_ROOK;
			if (bit & st.board.bishops) dst = WHITE_BISHOP;
			if (bit & st.board.knights) dst = WHITE_KNIGHT;
			if (bit & st.board.pawns) dst = WHITE_PAWN;
		}
		if (bit & st.board.black)
		{
			if (bit & st.board.kings) dst = BLACK_KING;
			if (bit & st.board.queens) dst = BLACK_QUEEN;
			if (bit & st.board.rooks) dst = BLACK_ROOK;
			if (bit & st.board.bishops) dst = BLACK_BISHOP;
			if (bit & st.board.knights) dst = BLACK_KNIGHT;
			if (bit & st.board.pawns) dst = BLACK_PAWN;
		}
	}
	return codec.toFEN();
}

CastlingSquares::CastlingSquares(MoveType type)
{
	assert(Move({}, {}, type).isCastlingMove());
	switch (type)
	{
	case MoveType::WHITE_KINGSIDE_CASTLE: 
		kingStart = { 4, 7 }; kingEnd = { 6,7 }; rookStart = { 7,7 }; rookEnd = { 5,7 }; break;
	case MoveType::BLACK_KINGSIDE_CASTLE:
		kingStart = { 4, 0 }; kingEnd = { 6,0 }; rookStart = { 7,0 }; rookEnd = { 5,0 }; break;
	case MoveType::WHITE_QUEENSIDE_CASTLE:
		kingStart = { 4,7 }; kingEnd = { 2, 7 }; rookStart = { 0, 7 }; rookEnd = { 3,7 }; break;
	case MoveType::BLACK_QUEENSIDE_CASTLE:
		kingStart = { 4,0 }; kingEnd = { 2, 0 }; rookStart = { 0, 0 }; rookEnd = { 3,0 }; break;
	default:
		break;
	}
}

#pragma warning(pop) //restore too much stack usage warn