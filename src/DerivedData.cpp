#include "DerivedData.h"
#include "GameState.h"
#include <cassert>
#include "globals.h"
#include "BitRange.h"

//Scans a ray originating at sqaure ind going in direction D
//Checks for obstructions on the way and returns the bit mask of the squares the ray can travel to unimpeded
//Correctly takes into account allies and enemies (stops at first enemy (capture) or right before first ally on the way)
template<Direction D>
uint64_t scanRay(uint64_t ind, uint64_t allies, uint64_t enemies, const Board& board)
{
	using enum Direction;
	uint64_t ray;
	if constexpr (D == WHITE_PAWN_FORWARD) ray = globals.whitePawnMoves[ind];
	else if constexpr (D == BLACK_PAWN_FORWARD) ray = globals.blackPawnMoves[ind];
	else ray = globals.directionRaysByOrigin[ind][size_t(D)];

	uint64_t notEmpty = board.white | board.black;
	uint64_t occludersMask = ray & notEmpty;
	if (!occludersMask) return ray;

	//TODO: lzcnt/tzcnt return 64 for all zeroes, and shifting by that is UB (in fact, it breaks on my system by rejecting paths that are correct). 
	//Thus, branches for now. Think about ways of removing branches

	uint64_t firstOccluderInd; //index of first occluder on the path, does not differentiate teams
	uint64_t pathable; //mask indicating pathable squares (1 for steps before first occluder, 0 after)
	//tzcnt and lzcnt basically scan the board in different directions, thus, the order defines first occluder index and what counts as "before first occluder"
	if constexpr (D == LEFT || D == UP || D == LEFT_UP || D == RIGHT_UP || D == WHITE_PAWN_FORWARD)
	{
		firstOccluderInd = 63 - std::countl_zero(occludersMask);
		pathable = ray & ~((1ull << firstOccluderInd) - 1);
	}
	else
	{
		firstOccluderInd = std::countr_zero(occludersMask);
		uint64_t shiftMsk = 1ull << firstOccluderInd; //since shift by variable 64 is UB, an occluder at 63 (h1) would break naive 1ull<<(firstOccluderInd+1))
		pathable = ray & ((shiftMsk << 1) - 1);
	}
	return pathable;
}

DerivedData::DerivedData(GameState& gs, DeriveOptions opts)
{
	assert(std::popcount(gs.st.board.kings) == 2);
	assert(std::popcount(gs.st.board.kings & gs.st.board.white) == 1);
	assert(std::popcount(gs.st.board.kings & gs.st.board.black) == 1);
	//motionMatrix = { 0 };

	const uint64_t notEmpty = gs.st.board.white | gs.st.board.black, empty = ~notEmpty;
	white.allies = black.enemies = gs.st.board.white;
	white.enemies = black.allies = gs.st.board.black;

	white.kingBit = gs.st.board.kings & gs.st.board.white;
	black.kingBit = gs.st.board.kings & gs.st.board.black;
	white.kingIndex = std::countr_zero(white.kingBit);
	black.kingIndex = std::countr_zero(black.kingBit);

	white.pawnMoves = globals.whitePawnMoves.data();
	black.pawnMoves = globals.blackPawnMoves.data();
	white.pawnCaptures = globals.whitePawnCaptures.data();
	black.pawnCaptures = globals.blackPawnCaptures.data();

	white.kings = gs.st.board.kings & gs.st.board.white;
	white.queens = gs.st.board.queens & gs.st.board.white;
	white.rooks = gs.st.board.rooks & gs.st.board.white;
	white.bishops = gs.st.board.bishops & gs.st.board.white;
	white.knights = gs.st.board.knights & gs.st.board.white;
	white.pawns = gs.st.board.pawns & gs.st.board.white;
	black.kings = gs.st.board.kings & gs.st.board.black;
	black.queens = gs.st.board.queens & gs.st.board.black;
	black.rooks = gs.st.board.rooks & gs.st.board.black;
	black.bishops = gs.st.board.bishops & gs.st.board.black;
	black.knights = gs.st.board.knights & gs.st.board.black;
	black.pawns = gs.st.board.pawns & gs.st.board.black;

	//auto& alliesInfo = gs.st.whitesTurn ? white : black;
	//auto& enemiesInfo = gs.st.whitesTurn ? black : white;

	using enum Direction;
	using enum MoveType;
	//using enum PieceType;
	using enum TeamedPieceType;

	//unpacks the moves bitmask and pushes it's moves into the move ligs.st. 
	//if promotions == false (default), only pushes movements to destination squares
	//otherwise, pushes only movements to destination squares WITH promotion (all 4 possible promotions pushed)
	auto commit_moves = [&](uint64_t moves, uint64_t pieceInd, bool promotions = false) {
		while (moves)
		{
			uint64_t pathDstInd = std::countr_zero(moves);
			if (!promotions) legalMoves.push_back({ Square(pieceInd),Square(pathDstInd), MoveType::MOVE_TO_SQUARE });
			else
			{
				for (auto it : { MOVE_AND_PROMOTE_TO_QUEEN, MOVE_AND_PROMOTE_TO_ROOK, MOVE_AND_PROMOTE_TO_BISHOP, MOVE_AND_PROMOTE_TO_KNIGHT })
					legalMoves.push_back({ Square(pieceInd),Square(pathDstInd), it });
			}
			moves &= ~(1ull << pathDstInd);
		}
		};
	//on our board, tzcnt basically scans from from top-left to bottom right, lzcnt - from bottom-right to top-left (inverse of lzcnt)
	//Thus, one such instruction can do entire loop's worth of scanning

	auto make_moves = [&]<TeamedPieceType teamedType>()
	{
		static_assert(teamedType != TeamedPieceType::EMPTY);// && teamedType != TeamedPieceType::BLACK_KING && teamedType != WHITE_KING);
		constexpr Team team = Piece(teamedType).getTeam();
		constexpr PieceType type = Piece(teamedType).getType();

		auto& ourTeam = team == Team::WHITE ? white : black;
		auto& enemyTeam = team == Team::WHITE ? black : white;
		uint64_t pieces;
		if constexpr (type == PieceType::KING) pieces = ourTeam.kings;
		else if constexpr (type == PieceType::QUEEN) pieces = ourTeam.queens;
		else if constexpr (type == PieceType::ROOK) pieces = ourTeam.rooks;
		else if constexpr (type == PieceType::BISHOP) pieces = ourTeam.bishops;
		else if constexpr (type == PieceType::KNIGHT) pieces = ourTeam.knights;
		else pieces = ourTeam.pawns;

		while (pieces)
		{
			uint64_t ind = std::countr_zero(pieces);
			uint64_t moves = 0;
			if constexpr (type == PieceType::KNIGHT) moves = globals.knightMoves[ind];
			if constexpr (type == PieceType::KING) moves = globals.kingMoves[ind];
			if constexpr (type == PieceType::ROOK || type == PieceType::QUEEN) moves |= getSquaresAttackedByRookAt(ind, ourTeam.allies, gs.st.board);
			if constexpr (type == PieceType::BISHOP || type == PieceType::QUEEN) moves |= getSquaresAttackedByBishopAt(ind, ourTeam.allies, gs.st.board);
			if constexpr (type == PieceType::PAWN) moves = ourTeam.pawnCaptures[ind]; //since the further code records it to attacked squares, put only captures here

			bool commit = opts.makeLegalMoveList && (gs.st.whitesTurn == (team == Team::WHITE));
			ourTeam.attackedSquares |= moves;

			if (commit)
			{
				if constexpr (type == PieceType::PAWN)
				{
					uint64_t captures = moves & ourTeam.enemies & ~gs.st.board.kings;
					uint64_t scanResult = scanRay<team == Team::WHITE ? WHITE_PAWN_FORWARD : BLACK_PAWN_FORWARD>(ind, ourTeam.allies, ourTeam.enemies, gs.st.board);
					uint64_t nonCaptures = scanResult & empty & ourTeam.pawnMoves[ind];
					uint64_t enpassantIndex = std::countr_zero(gs.st.enpassant);
					uint64_t enpassant = gs.st.enpassant & ourTeam.pawnCaptures[ind];

					bool promo = (teamedType == WHITE_PAWN && ind >= 8 && ind < 16) || (teamedType == BLACK_PAWN && ind >= 48 && ind < 56);
					commit_moves(captures, ind, promo);
					commit_moves(nonCaptures, ind, promo);
					if (enpassant) legalMoves.push_back(Move(ind, enpassantIndex, EN_PASSANT_CAPTURE));
				}
				else commit_moves(moves & ~ourTeam.allies & ~gs.st.board.kings, ind);
			}

			pieces &= ~(1ull << ind);
		}
	};

	make_moves.operator() < WHITE_QUEEN > ();
	make_moves.operator() < BLACK_QUEEN > ();
	make_moves.operator() < WHITE_ROOK > ();
	make_moves.operator() < BLACK_ROOK > ();
	make_moves.operator() < WHITE_BISHOP > ();
	make_moves.operator() < BLACK_BISHOP > ();
	make_moves.operator() < WHITE_KNIGHT > ();
	make_moves.operator() < BLACK_KNIGHT > ();
	make_moves.operator() < WHITE_PAWN > ();
	make_moves.operator() < BLACK_PAWN > ();
	make_moves.operator() < WHITE_KING > ();
	make_moves.operator() < BLACK_KING > ();

	auto& teamToMoveInfo = gs.st.whitesTurn ? white : black;
	auto& opponentTeamInfo = gs.st.whitesTurn ? black : white;

	white.checkers = gs.st.board.kings & gs.st.board.white & black.attackedSquares; //TODO: make it proper checking pieces!
	black.checkers = gs.st.board.kings & gs.st.board.black & white.attackedSquares;

	if (opts.makeLegalMoveList)
	{
		//now all pseudo legal moves are in the list, the list needs to be filtered to remove moves that put/leave the moving team's king in check
		//final filter: disallow moves that put or leave our king in check
		DeriveOptions opts2;
		opts2.makeLegalMoveList = false;
		opts2.skipPinChecks = true;
		bool savedWhitesTurn = gs.st.whitesTurn;
		uint64_t safeSquares = ~(opponentTeamInfo.attackedSquares); //FIXME: not exactly, enemies defended by other enemies still considered safe here, should fix!
		uint64_t checkerCount = std::popcount(teamToMoveInfo.checkers);
		//uint64_t checkers = savedWhitesTurn ? white.checkers : black.checkers;
		for (int i = 0; i < legalMoves.size(); ++i)
		{
			bool skipDueToQuietness = [&](Move m) {
				if (!opts.skipQuietMoves) return false;
				if (m.isCastlingMove()) return true;
				if (m.isPromotionMove()) return false;
				if ((1ull << m.to.toIndex()) & teamToMoveInfo.enemies) return false; //normal capture
				if (m.type == EN_PASSANT_CAPTURE) return false;
				return true;
				}(legalMoves[i]);

			enum { UNKNOWN, LEGAL, ILLEGAL } legality = [&](Move move) {
				if (move.from.toIndex() == teamToMoveInfo.kingIndex) return safeSquares & (1ull << legalMoves[i].to.toIndex()) ? UNKNOWN : ILLEGAL; //DO NOT change UNKNOWN to LEGAL, for some reason, this check is not good enough for that. The ILLEGAL case is correct.
				if (move.type == EN_PASSANT_CAPTURE) return UNKNOWN; //always check legality of en passant moves explicitly, since it's hard to properly account multiple piece moves at once
				if (checkerCount == 0) //non-king pieces cannot be pinned if they are not attacked by enemies
				{
					uint64_t srcBit = (1ull << move.from.toIndex());
					if (safeSquares & srcBit) return LEGAL;
				}
				if (checkerCount > 1) return ILLEGAL; //non-king moves on multiple check are not allowed
				return UNKNOWN;
			}(legalMoves[i]);
			
			if (legality == UNKNOWN)
			{
				//check legality if not known if: "noisy" move OR if we haven't got a single legal move yet
				if (!hasAnyLegalMoves || !skipDueToQuietness)
				{
					Board modBoard = gs.makeMoveBoardMotionOnly(legalMoves[i]);
					uint64_t kingIndex = std::countr_zero(modBoard.kings & (savedWhitesTurn ? modBoard.white : modBoard.black));
					legality = isSquareAttacked(kingIndex, savedWhitesTurn, modBoard) ? ILLEGAL : LEGAL;
				}
			}
			
			if (legality == LEGAL) hasAnyLegalMoves = true;
			assert(legality == UNKNOWN || (legality == (isPseudoLegalMoveFullyLegal(legalMoves[i], gs) ? LEGAL : ILLEGAL)));
			if (skipDueToQuietness || legality == ILLEGAL)
			{
				legalMoves[i--] = legalMoves.back();
				legalMoves.pop_back();
			}
		}

		size_t sizeBeforeCastles = legalMoves.size();
		//the castlings already include legality checking, so they bypass the normal filtering loop
		if (gs.st.whitesTurn)
		{
			if (gs.st.castlingRights.whiteKingside)
			{
				uint64_t emptyCheck = (1ull << 61) | (1ull << 62);
				uint64_t checkCheck = (1ull << 60) | (1ull << 61) | (1ull << 62);
				if (!(notEmpty & emptyCheck) && !(opponentTeamInfo.attackedSquares & checkCheck)) legalMoves.push_back(Move({}, {}, MoveType::WHITE_KINGSIDE_CASTLE));
			}
			if (gs.st.castlingRights.whiteQueenside)
			{
				uint64_t emptyCheck = (1ull << 57) | (1ull << 58) | (1ull << 59);
				uint64_t checkCheck = (1ull << 58) | (1ull << 59) | (1ull << 60);
				if (!(notEmpty & emptyCheck) && !(opponentTeamInfo.attackedSquares & checkCheck)) legalMoves.push_back(Move({}, {}, MoveType::WHITE_QUEENSIDE_CASTLE));
			}
		}
		else
		{
			if (gs.st.castlingRights.blackKingside)
			{
				uint64_t emptyCheck = (1ull << 5) | (1ull << 6);
				uint64_t checkCheck = (1ull << 4) | (1ull << 5) | (1ull << 6);
				if (!(notEmpty & emptyCheck) && !(opponentTeamInfo.attackedSquares & checkCheck)) legalMoves.push_back(Move({}, {}, MoveType::BLACK_KINGSIDE_CASTLE));
			}
			if (gs.st.castlingRights.blackQueenside)
			{
				uint64_t emptyCheck = (1ull << 1) | (1ull << 2) | (1ull << 3);
				uint64_t checkCheck = (1ull << 2) | (1ull << 3) | (1ull << 4);
				if (!(notEmpty & emptyCheck) && !(opponentTeamInfo.attackedSquares & checkCheck)) legalMoves.push_back(Move({}, {}, MoveType::BLACK_QUEENSIDE_CASTLE));
			}
		}
		if (opts.skipQuietMoves)
		{
			if (sizeBeforeCastles < legalMoves.size()) {
				hasAnyLegalMoves = true;
				legalMoves.resize(sizeBeforeCastles); //castlings are considered quiet, so remove them if skipping quiet moves
			}
		}
	}

	//TODO: maybe can put game status update here too?
	//TODO: add attackers and defender matrices and check king check avoidance with them instead of emulating move?
}

bool isSquareAttacked(uint64_t sqInd, bool forWhite, const Board& board)
{
	//abusing the symmetry of attacks:
	//If a square is attacked by knight/king, then knight/king at this square can also attack the attacker
	uint64_t enemies = forWhite ? board.black : board.white;
	uint64_t allies = forWhite ? board.white : board.black;
	if (board.knights & enemies & globals.knightMoves[sqInd]) return true;
	if (board.kings & enemies & globals.kingMoves[sqInd]) return true;

	//Same for sliders. If enemy slider is attacked by us, then we are also attacked
	uint64_t sqBit = 1ull << sqInd;
	if (getSquaresAttackedByBishopAt(sqInd, allies, board) & enemies & (board.bishops | board.queens)) return true;
	if (getSquaresAttackedByRookAt(sqInd, allies, board) & enemies & (board.rooks | board.queens)) return true;

	if (forWhite) return globals.whitePawnCaptures[sqInd] & enemies & board.pawns; //TODO: is this correct?
	else return globals.blackPawnCaptures[sqInd] & enemies & board.pawns;
	return false;
}

bool isPseudoLegalMoveFullyLegal(Move move, GameState& gs)
{
	Board modBoard = gs.makeMoveBoardMotionOnly(move);
	bool whitesTurn = gs.st.whitesTurn;
	uint64_t kingIndex = std::countr_zero(modBoard.kings & (whitesTurn ? modBoard.white : modBoard.black));
	return !isSquareAttacked(kingIndex, whitesTurn, modBoard);
}

void getAttackedSquares(const Board& board, uint64_t* outWhite, uint64_t* outBlack)
{
	if (outWhite)
	{
		*outWhite = 0;
		for (uint64_t ind : BitRange(board.white & board.pawns)) *outWhite |= globals.whitePawnCaptures[ind];
		for (uint64_t ind : BitRange(board.white & board.knights)) *outWhite |= globals.knightMoves[ind];
		for (uint64_t ind : BitRange(board.white & board.kings)) *outWhite |= globals.kingMoves[ind];
		for (uint64_t ind : BitRange(board.white & (board.bishops | board.queens))) *outWhite |= getSquaresAttackedByBishopAt(ind, board.white, board);
		for (uint64_t ind : BitRange(board.white & (board.rooks | board.queens))) *outWhite |= getSquaresAttackedByRookAt(ind, board.white, board);
	}
	if (outBlack)
	{
		*outBlack = 0;
		for (uint64_t ind : BitRange(board.black& board.pawns)) *outBlack |= globals.blackPawnCaptures[ind];
		for (uint64_t ind : BitRange(board.black& board.knights)) *outBlack |= globals.knightMoves[ind];
		for (uint64_t ind : BitRange(board.black& board.kings)) *outBlack |= globals.kingMoves[ind];
		for (uint64_t ind : BitRange(board.black& (board.bishops | board.queens))) *outBlack |= getSquaresAttackedByBishopAt(ind, board.black, board);
		for (uint64_t ind : BitRange(board.black& (board.rooks | board.queens))) *outBlack |= getSquaresAttackedByRookAt(ind, board.black, board);
	}
}

uint64_t getSquaresAttackedByRookAt(uint64_t ind, uint64_t rookAllies, const Board& board)
{
	using enum Direction;
	uint64_t empty = ~(board.white | board.black);
	uint64_t paths = scanRay<LEFT>(ind, rookAllies, ~rookAllies & ~empty, board);
	paths |= scanRay<RIGHT>(ind, rookAllies, ~rookAllies & ~empty, board);
	paths |= scanRay<UP>(ind, rookAllies, ~rookAllies & ~empty, board);
	paths |= scanRay<DOWN>(ind, rookAllies, ~rookAllies & ~empty, board);
	return paths;
}

uint64_t getSquaresAttackedByBishopAt(uint64_t ind, uint64_t bishopAllies, const Board& board)
{
	using enum Direction;
	uint64_t empty = ~(board.white | board.black);
	uint64_t paths = scanRay<LEFT_UP>(ind, bishopAllies, ~bishopAllies & ~empty, board);
	paths |= scanRay<RIGHT_UP>(ind, bishopAllies, ~bishopAllies & ~empty, board);
	paths |= scanRay<LEFT_DOWN>(ind, bishopAllies, ~bishopAllies & ~empty, board);
	paths |= scanRay<RIGHT_DOWN>(ind, bishopAllies, ~bishopAllies & ~empty, board);
	return paths;
}