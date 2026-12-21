#include "Search.h"
#include "UCI_Codec.h"
#include "globals.h"
#include "GameState.h"
#include <bit>
#include <tbprobe.h>
#include <algorithm>
#include <iostream>
#include "TraductusException.h"
#include "UCI_Printer.h"
#include "BitRange.h"

struct SearchInterruptedException
{
};
constexpr std::array<float, 64> knightMult = {
	0.3, 0.4, 0.5, 0.6, 0.6, 0.5, 0.4, 0.3,
	0.5, 0.6, 0.6, 0.7, 0.7, 0.6, 0.5, 0.4,
	0.6, 0.7, 0.75, 0.75, 0.75, 0.7, 0.65, 0.5,
	0.6, 0.7, 0.9, 0.9, 0.9, 0.9, 0.8, 0.7,
	0.6, 0.7, 0.9, 0.9, 0.9, 0.9, 0.8, 0.7,
	0.6, 0.7, 0.75, 0.75, 0.75, 0.7, 0.65, 0.5,
	0.5, 0.6, 0.6, 0.7, 0.7, 0.6, 0.5, 0.4,
};
constexpr std::array<float, 64> bishopMult = {
	1, 1, 1, 1, 1, 1, 1, 1,
	0.95, 0.95, 0.95, 0.95, 0.95, 0.95, 0.95, 0.95,
	0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9,
	0.85, 0.85, 0.85, 0.85, 0.85, 0.85, 0.85, 0.85,
	0.85, 0.85, 0.85, 0.85, 0.85, 0.85, 0.85, 0.85,
	0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9,
	0.95, 0.95, 0.95, 0.95, 0.95, 0.95, 0.95, 0.95,
	1, 1, 1, 1, 1, 1, 1, 1,
};

constexpr std::array<float, 64> pawnMultWhite = {
	1.5, 1.5, 1.5, 1.5, 1.5, 1.5, 1.5, 1.5, //8
	1.4, 1.4, 1.4, 1.4, 1.4, 1.4, 1.4, 1.4, //7
	1.3, 1.3, 1.3, 1.35, 1.35, 1.32, 1.31, 1.3, //6
	1.2, 1.2, 1.2, 1.25, 1.25, 1.22, 1.21, 1.2, //5
	1.1, 1.1, 1.1, 1.15, 1.15, 1.12, 1.11, 1.1, //4
	1.0, 1.0, 1.03, 1.05, 1.05, 1.03, 1.0, 1.0, //3
	1, 1, 1, 1, 1, 1, 1, 1, //2 
	1, 1, 1, 1, 1, 1, 1, 1, //1
};

const std::array<float, 64> pawnMultBlack = []()
	{
		std::array<float, 64> ret = { 1 };
		for (auto sq : Square::all_inBounds())
		{
			Square mirror(sq.x, 7 - sq.y);
			ret[mirror.toIndex()] = pawnMultWhite[sq.toIndex()];
		}
		return ret;
	}();

SearchReturn Search::findBestMove(const SearchParams& inpParams)
{
	nodesSearched = qnodes = tbHits = seldepth = 0;
	firstChildFlagTaken = false;
	this->params = inpParams;
	UCI_Printer::clear();

	if (!params.maxDepth && !params.softDeadline && !params.hardDeadline && !params.nodeBudget) //safeguard to prevent infinite search
	{
		std::cerr << "Search termination conditions are not specified, falling back to soft 10, hard 20 sec time budget.\n";
		params.softDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
		params.hardDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
	}

	if (params.hardDeadline && params.softDeadline && *params.softDeadline >= *params.hardDeadline) throw TraductusException("Search: soft deadline should be earlier than hard deadline");

	SearchReturn ret;
	auto searchStartTime = std::chrono::steady_clock::now();

	SearchReturnChild childRet;
	std::vector<double> timeHistory;
	std::vector<uint64_t> nodeHistory;

	//int infoLinesPrinted = 0;
	auto push_to_uci = [&](const std::optional<SearchReturnChild>& finishedSearch, int depth) {
		auto searchEndTime = std::chrono::steady_clock::now();

		UCI_InfoLine uciInfoLine;
		globals.transpositionTable.appendStatsToUCI(ret.uci, &uciInfoLine);
		globals.transpositionTable.resetStats();
		double searchSeconds = std::chrono::duration<double>(searchEndTime - searchStartTime).count();
		uciInfoLine.nodes = nodesSearched;
		uciInfoLine.time = searchSeconds * 1000;
		uciInfoLine.nps = nodesSearched / searchSeconds;
		uciInfoLine.tbhits = tbHits;
		timeHistory.push_back(searchSeconds);
		nodeHistory.push_back(nodesSearched);
		if (finishedSearch)
		{
			//ret.endgameTablebaseHit = endgameTablebaseHit;
			uciInfoLine.depth = depth;
			uciInfoLine.mate = finishedSearch->eval.getMateTurns(gs.st.whitesTurn);
			uciInfoLine.seldepth = seldepth;
			uciInfoLine.qnodes = qnodes;
			if (!uciInfoLine.mate) uciInfoLine.cp = finishedSearch->eval.valueFor(gs.st.whitesTurn) * 100;

			for (const auto& it : finishedSearch->pv.getMoves()) uciInfoLine.pv.push_back(it);
			ret.uci.bestmove = finishedSearch->bestMove;
		}

		ret.uci.infoLines.emplace_back(uciInfoLine);
		auto mv = ret.uci.bestmove;
		auto ponder = ret.uci.ponder;
		ret.uci.bestmove = ret.uci.ponder = std::nullopt; //avoid printing these mid-search to not break UCI

		std::cout << UCI_Printer::serializeWithLineDedup(ret.uci) << "info string\n";
		ret.uci.bestmove = mv;
		ret.uci.ponder = ponder;
		};

	int preSearchPly = gs.getRollbackIndex();
	if (probeEndgameTablebases(childRet, true, 0))
	{
		//assert(childRet.bestMove.has_value()); //successfull root lookup should always return a move
		++tbHits;
		push_to_uci(childRet, 1);
	}
	else
	{
		for (int i = 1; i < 256; ++i)
		{
			if (params.softDeadline && i > 1 && std::chrono::steady_clock::now() >= *params.softDeadline) break;
			this->baseDepth = i;
			//Yes, maxDepth shouldn't be decremented, since we didn't perform any search in findBestMove yet. 
			//This function only checks endgame tables, sets up initial search and manages the feedback to UCI/GUI
			std::optional<SearchReturnChild> finishedSearch;
			try
			{
				finishedSearch = findBestMoveInner(1, i, -INFINITY, INFINITY);
				childRet = finishedSearch.value();
			}
			//diallow interruption exception to propagate further. finishedSearch is nullopt here, so that can be used to see if we can use the result
			catch (const SearchInterruptedException&)
			{
			}

			push_to_uci(finishedSearch, i);
			if (params.softDeadline && timeHistory.size() >= 2)
			{
				double timeDeltaSec = timeHistory.back() - timeHistory[timeHistory.size() - 2];
				uint64_t nodeDelta = nodeHistory.back() - nodeHistory[nodeHistory.size() - 2];
				double lastMult = timeHistory.back() / timeHistory[timeHistory.size() - 2];
				lastMult = std::clamp<double>(lastMult, 2, 11);

				if (timeDeltaSec < 0.1) lastMult = double(nodeHistory.back()) / double(nodeHistory[nodeHistory.size() - 2]);
				double expectedNextSearchFinishTime = timeDeltaSec * lastMult;

				UCI_InfoLine expectLine;
				expectLine.string = (std::stringstream() << "Expected next iteration finish time: " << expectedNextSearchFinishTime << " sec").str();
				ret.uci.infoLines.push_back(expectLine);

				if (searchStartTime + std::chrono::duration<double>(expectedNextSearchFinishTime) >= *params.softDeadline) break;
			}
			
			if (!finishedSearch) break;
			if (params.maxDepth && i >= params.maxDepth) break;
		}
	}
	this->gs.rollback(preSearchPly); //ensure proper game state, since exception may be thrown out of inner searches

	return ret;
}

Evaluation Search::evaluateCurrentPosition(const DerivedData* dd)
{
	float whiteScore =
		std::popcount(gs.st.board.white & gs.st.board.queens) * 9.f +
		std::popcount(gs.st.board.white & gs.st.board.rooks) * 5.f +
		std::popcount(gs.st.board.white & gs.st.board.bishops) * 3.1f +
		std::popcount(gs.st.board.white & gs.st.board.knights) * 3.f;
	float blackScore =
		std::popcount(gs.st.board.black & gs.st.board.queens) * 9.f +
		std::popcount(gs.st.board.black & gs.st.board.rooks) * 5.f +
		std::popcount(gs.st.board.black & gs.st.board.bishops) * 3.1f +
		std::popcount(gs.st.board.black & gs.st.board.knights) * 3.f;

	for (uint64_t ind : BitRange(gs.st.board.white& gs.st.board.pawns)) whiteScore += pawnMultWhite[ind];
	for (uint64_t ind : BitRange(gs.st.board.black& gs.st.board.pawns)) blackScore += pawnMultBlack[ind];

	bool whiteBishopPair = (gs.st.board.white & gs.st.board.bishops & globals.lightSquares) && (gs.st.board.white & gs.st.board.bishops & globals.darkSquares);
	bool blackBishopPair = (gs.st.board.black & gs.st.board.bishops & globals.lightSquares) && (gs.st.board.black & gs.st.board.bishops & globals.darkSquares);
	whiteScore += 0.15f * whiteBishopPair;
	blackScore += 0.15f * blackBishopPair;

	float score = whiteScore - blackScore;
	uint64_t squaresAttackedWhite, squaresAttackedBlack;
	if (dd)
	{
		squaresAttackedBlack = dd->black.attackedSquares;
		squaresAttackedWhite = dd->white.attackedSquares;
	}
	else getAttackedSquares(gs.st.board, &squaresAttackedWhite, &squaresAttackedBlack);
	
	uint64_t defendedAlliesWhite = gs.st.board.white & squaresAttackedWhite;
	uint64_t defendedAlliesBlack = gs.st.board.black & squaresAttackedBlack;
	uint64_t attackedEnemiesWhite = gs.st.board.black & squaresAttackedWhite;
	uint64_t attackedEnemiesBlack = gs.st.board.white & squaresAttackedBlack;
	score += (std::popcount(squaresAttackedWhite) - std::popcount(squaresAttackedBlack)) * 0.02f;
	score += (std::popcount(defendedAlliesWhite) - std::popcount(defendedAlliesBlack)) * 0.05f;
	score += (std::popcount(attackedEnemiesWhite) - std::popcount(attackedEnemiesBlack)) * 0.09f;

	return Evaluation(score, true);
}


Search::SearchReturnChild Search::findBestMoveInner(int currentDepth, int remainingDepth, float alpha, float beta)
{
	//depth 1 search always ignores limitations to not break everything upstream (since search must return a best move, only finished searches can be used)
	assert(currentDepth >= 0);
	//assert(remainingDepth >= 0);
	if (currentDepth != 1 && nodesSearched % 1024 == 0)
	{
		if ((params.nodeBudget && nodesSearched >= params.nodeBudget) || (params.hardDeadline && std::chrono::steady_clock::now() >= *params.hardDeadline)) throw SearchInterruptedException();
	}
	SearchReturnChild ret;
	nodesSearched++;
	seldepth = std::max(seldepth, currentDepth);
	if (probeEndgameTablebases(ret, false, currentDepth))
	{
		++tbHits;
		return ret;
	}
	
	bool iamFirst = !firstChildFlagTaken;
	if (iamFirst) firstChildFlagTaken = true;

	bool searchTeam = gs.st.whitesTurn;
	uint64_t stateHash = gs.hash();
	TranspositionTableEntry* ttHit = nullptr;
	const float originalAlpha = alpha, originalBeta = beta;
	bool currSideChecked = gs.isTeamToMoveInCheck();
	bool stopExtending = currentDepth > baseDepth + 3;
	if (currSideChecked && !stopExtending) remainingDepth = std::max(1, remainingDepth);
	if (remainingDepth > 0)
	{
		ttHit = globals.transpositionTable.get(stateHash);
		if (ttHit)
		{
			const auto& entry = *ttHit;
			if (entry.depth >= remainingDepth)
			{
				switch (entry.bound)
				{
				case TTBound::EXACT:
					if (entry.bestMoveValid)
					{
						ret.eval = entry.eval;
						ret.bestMove = entry.bestMove;
						return ret;
					}
					break;
				case TTBound::LOWER:
					alpha = std::max(alpha, entry.eval.valueFor(searchTeam));
					break;
				case TTBound::UPPER:
					beta = std::min(beta, entry.eval.valueFor(searchTeam));
					break;
				}

				if (alpha >= beta && entry.bestMoveValid)
				{
					ret.eval = entry.eval;
					ret.bestMove = entry.bestMove;
					return ret;
				}
			}
		}
	}
	DerivedData dd(gs);
	gs.updateStatus(&dd);

	bool addToTT = true;
	TTBound ttBoundType = TTBound::EXACT;
	//First, see if we're already done before any search
	if (auto e = evaluateIfTerminal(currentDepth, &dd)) ret.eval = *e;
	else if (remainingDepth <= 0) ret.eval = quiescence(currentDepth, 16, alpha, beta);
	else //else if there's depth remaining, search recursively
	{
		ret.eval = Evaluation(-INFINITY, searchTeam);
		if (globals.nullMovePruningAllowed && !currSideChecked && (gs.st.board.knights | gs.st.board.bishops | gs.st.board.rooks | gs.st.board.queens))
		{
			int r = 3;
			//if (remainingDepth > r)
			{
				gs.makeNullMove();
				SearchReturnChild nullMoveSearch = findBestMoveInner(1, remainingDepth - r, -beta, 1 - beta);
				gs.rollback();
				if (nullMoveSearch.eval.valueFor(searchTeam) >= beta)
				{
					ret.eval = nullMoveSearch.eval;
					return ret;
				}
			}
		}

		struct MoveInfo
		{
			enum Order
			{
				TT_MOVE,
				PROMOTIONS,
				CHECKS,
				CAPTURES,
				OTHER,
			};

			Move move;
			Order order;
			float value; //value comparable only within same order type
			
			bool operator<(const MoveInfo& other) const
			{
				if (order != other.order) return order < other.order;
				return value > other.value; //yes, greater, since we want better valued moves sorted first. Yes, we can override the sort pred, but nah
			}
		};
		
		PreallocatedArray<MoveInfo, MAX_MOVES> orderedMoves;
		uint64_t notEmpty = gs.st.board.white | gs.st.board.black;
		bool hasTTMove = ttHit && ttHit->bestMoveValid;
		for (auto& it : dd.legalMoves)
		{
			MoveInfo info;
			info.move = it;
			Piece victim = gs.getPieceAt(it.to);
			if (hasTTMove && ttHit->bestMove == it) { info.order = MoveInfo::TT_MOVE; }
			else if (auto promo = it.getPromotionTarget()) 
			{ 
				info.order = MoveInfo::PROMOTIONS;
				//prioritze promotions to higher value pieces, even better if they're captures, but better piece for us is still better, thus this expression 
				//i.e. promotion to queen ~ 90 + value of captured piece, to rook ~ 50 + captured piece, where captured piece is ~ traditional point system (1/3/3/5/9)
				//it doesn't really matter that much, since it's just ordering and actual evaluation is more thorough
				info.value = globals.mvvLvaVictimValue[*promo] + globals.mvvLvaAttackerValue[victim.type];
			}
			else
			{
				uint64_t dstBit = 1ull << it.to.toIndex();
				Piece attacker = gs.getPieceAt(it.from);
				bool enpassant = gs.st.enpassant == dstBit && attacker.type == PieceType::PAWN;
				bool isCapture = it.isMotionMove() && ((notEmpty & (1ull << it.to.toIndex())) || enpassant);
				if (isCapture)
				{
					float exchangeValue;
					if (enpassant) exchangeValue = globals.mvvLvaVictimValue[PieceType::PAWN] - globals.mvvLvaAttackerValue[PieceType::PAWN];
					else
					{
						exchangeValue = globals.mvvLvaVictimValue[victim.type] - globals.mvvLvaAttackerValue[attacker.type];
					}
					info.order = MoveInfo::CAPTURES;
					info.value = exchangeValue;
				}
				else
				{
					gs.makeMove(it);
					info.value = evaluateCurrentPosition(nullptr).valueFor(searchTeam);
					info.order = gs.isTeamToMoveInCheck() ? MoveInfo::CHECKS : MoveInfo::OTHER;
					gs.rollback();
				}
			}
			orderedMoves.push_back(info);
		}

		std::sort(orderedMoves.begin(), orderedMoves.end());
		uint32_t piecesBefore = std::popcount(gs.st.board.white | gs.st.board.black);
		for (auto& info : orderedMoves)
		{
			gs.makeMove(info.move);
			const float childAlpha = -beta;
			const float childBeta = -alpha;
			int nextRemainingDepth = remainingDepth - 1;
			if (!stopExtending)
			{
				//extend on captures, checks and promotions. Can't just compare Order enum since TT move has it's own value for that!
				//Also, a move can be many types at once, or even capture+promotion+check at the same time.
				//Currently, we don't distinguish between them, but maybe we'll do in the future, so just recheck here
				uint32_t piecesAfter = std::popcount(gs.st.board.white | gs.st.board.black);
				if (gs.isTeamToMoveInCheck()) nextRemainingDepth = std::max(1, nextRemainingDepth);
			}
			SearchReturnChild subsearch = findBestMoveInner(currentDepth + 1, nextRemainingDepth, childAlpha, childBeta);

			float valForMe = subsearch.eval.valueFor(searchTeam);
			if (valForMe > ret.eval.valueFor(searchTeam))
			{
				ret.bestMove = info.move;
				ret.eval = subsearch.eval;
				ret.pv = PV::concat(info.move, subsearch.pv);
			}
			alpha = std::max(valForMe, alpha);

			gs.rollback();
			if (alpha >= beta) break;
		}

		if (remainingDepth < 1) addToTT = false;
		else
		{
			float evalForMe = ret.eval.valueFor(searchTeam);
			if (evalForMe <= originalAlpha) ttBoundType = TTBound::UPPER;
			else if (evalForMe >= originalBeta) ttBoundType = TTBound::LOWER;
			else ttBoundType = TTBound::EXACT;
		}
	}

	if (addToTT && remainingDepth >= 1)
	{
		TranspositionTableEntry entry;
		entry.depth = remainingDepth;
		entry.eval = ret.eval;
		entry.bestMoveValid = 1;
		entry.bestMove = ret.bestMove;
		entry.pawnCount = std::popcount(gs.st.board.pawns);
		entry.pieceCount = std::popcount(gs.st.board.white | gs.st.board.black);
		entry.castlingRights = gs.st.castlingRights.toUint();
		entry.bound = ttBoundType;
		globals.transpositionTable.tryInsert(stateHash, searchTeam, entry);
	}
	return ret;
}

Evaluation Search::quiescence(int currentDepth, int remainingDepth, float alpha, float beta)
{
	++nodesSearched;
	++qnodes;
	Evaluation ret = Evaluation(-INFINITY, gs.st.whitesTurn);
	DerivedData dd(gs);
	if (auto e = evaluateIfTerminal(currentDepth, &dd)) return *e;
	else if (remainingDepth <= 0) return evaluateCurrentPosition(&dd);
	else
	{
		bool searchTeam = gs.st.whitesTurn;
		bool checked = gs.isTeamToMoveInCheck();
		if (!checked)
		{
			Evaluation standPat = evaluateCurrentPosition(&dd);
			float score = standPat.valueFor(gs.st.whitesTurn);
			if (score >= beta) return standPat;
			alpha = std::max(alpha, score);
		}
		for (auto& move : dd.legalMoves)
		{
			//skip non-captures and non-promotions for 
			if (!checked)
			{
				if (!move.isMotionMove()) continue;
				uint64_t enemies = gs.st.whitesTurn ? gs.st.board.black : gs.st.board.white;
				if (!gs.isEnPassantMove(move) && !move.isPromotionMove() && !(enemies & (1ull << move.to.toIndex()))) continue;
			}

			gs.makeMove(move);
			const float childAlpha = -beta;
			const float childBeta = -alpha;
			Evaluation subsearch = quiescence(currentDepth + 1, remainingDepth - 1, childAlpha, childBeta);
			float score = subsearch.valueFor(searchTeam);
			if (score > ret.valueFor(searchTeam))
			{
				ret = subsearch;
			}
			alpha = std::max(score, alpha);
			gs.rollback();
			if (alpha >= beta) break;
			/*
			gs.makeMove(info.move);
			const float childAlpha = -beta;
			const float childBeta = -alpha;
			int nextRemainingDepth = remainingDepth - 1;
			if (!stopExtending)
			{
				//extend on captures, checks and promotions. Can't just compare Order enum since TT move has it's own value for that!
				//Also, a move can be many types at once, or even capture+promotion+check at the same time.
				//Currently, we don't distinguish between them, but maybe we'll do in the future, so just recheck here
				uint32_t piecesAfter = std::popcount(gs.st.board.white | gs.st.board.black);
				if (piecesBefore > piecesAfter || info.move.isPromotionMove() || gs.isTeamToMoveInCheck()) nextRemainingDepth = std::max(1, nextRemainingDepth);
			}
			SearchReturnChild subsearch = findBestMoveInner(currentDepth + 1, nextRemainingDepth, childAlpha, childBeta);

			float valForMe = subsearch.eval.valueFor(searchTeam);
			if (valForMe > ret.eval.valueFor(searchTeam))
			{
				ret.bestMove = info.move;
				ret.eval = subsearch.eval;
				ret.pv = PV::concat(info.move, subsearch.pv);
			}
			alpha = std::max(valForMe, alpha);

			gs.rollback();
			if (alpha >= beta) break;
			*/
		}
	}
	return ret;
}

std::optional<Evaluation> Search::evaluateIfTerminal(int currentDepth, const DerivedData* dd)
{
	gs.updateStatus(dd);
	switch (gs.gameStatus.value())
	{
	case GameStatus::WHITE_WON_BY_CHECKMATE:
		return Evaluation::fromMatePlies(currentDepth, true);
	case GameStatus::BLACK_WON_BY_CHECKMATE:
		return Evaluation::fromMatePlies(currentDepth, false);
	case GameStatus::DRAW_STALEMATE:
	case GameStatus::DRAW_THREEFOLD_REPETITION:
	case GameStatus::DRAW_FIFTY_MOVE_RULE:
	case GameStatus::DRAW_INSUFFICIENT_MATERIAL:
		return Evaluation(0, true);
	default:
		return std::nullopt;
	}
}

bool Search::probeEndgameTablebases(SearchReturnChild& out, bool rootNode, int currDepth)
{
	//assert(rootSearch || childSearch);
	if (std::popcount(gs.st.board.black | gs.st.board.white) > TB_LARGEST || (!rootNode && gs.st.halfmoves != 0) || !gs.st.castlingRights.nonePresent()) return false;

	//DO NOT pass gs.st.board stuff here without change, since Fathom uses different convention!!!!
	//Ours: a8=0, h8=7, ..., a1=56,h1=63
	//Fathom: a1=0 (!), h1 = 7, a8 = 56, h8 = 63
	uint64_t white = 0, black = 0, kings = 0, queens = 0, rooks = 0, bishops = 0, knights = 0, pawns = 0;
	for (int i = 0; i < 64; ++i)
	{
		uint64_t bit = 1ull << i;
		int fathomIndex = Square(i).toFathomIndex();
		black |= ((gs.st.board.black >> i) & 1ull) << fathomIndex;
		white |= ((gs.st.board.white >> i) & 1ull) << fathomIndex;

		kings |= ((gs.st.board.kings >> i) & 1ull) << fathomIndex;
		queens |= ((gs.st.board.queens >> i) & 1ull) << fathomIndex;
		rooks |= ((gs.st.board.rooks >> i) & 1ull) << fathomIndex;
		bishops |= ((gs.st.board.bishops >> i) & 1ull) << fathomIndex;
		knights |= ((gs.st.board.knights >> i) & 1ull) << fathomIndex;
		pawns |= ((gs.st.board.pawns >> i) & 1ull) << fathomIndex;
	}

	unsigned int tb_ret;
	int enpassantIndex = 0;
	if (gs.st.enpassant) enpassantIndex = Square(std::countr_zero(gs.st.enpassant)).toFathomIndex();
	auto fathom_wdl_to_eval = [&](int wdl)
		{
			switch (wdl)
			{
			case TB_WIN:
				return Evaluation::fromEndgameTablebasePlies(currDepth, gs.st.whitesTurn);
			case TB_CURSED_WIN:
			case TB_DRAW:
			case TB_BLESSED_LOSS:
				return Evaluation::fromEndgameTablebasePlies(0, gs.st.whitesTurn);
			case TB_LOSS:
				return Evaluation::fromEndgameTablebasePlies(currDepth, !gs.st.whitesTurn);
			default: throw TraductusException("Unknown TB_GET_WDL value: " + std::to_string(wdl));
			}
		};

	if (rootNode) //root can use probe_root directly
	{
		{
			std::lock_guard lck(globals.tablebase_mutex);
			tb_ret = tb_probe_root(white, black, kings, queens, rooks, bishops, knights, pawns, gs.st.halfmoves, false, enpassantIndex, gs.st.whitesTurn, nullptr);
		}

		if (tb_ret == TB_RESULT_FAILED) return false;
		if (tb_ret == TB_RESULT_CHECKMATE)
		{
			out.eval = Evaluation::fromMatePlies(currDepth, !gs.st.whitesTurn);
			return true;
		}
		else if (tb_ret == TB_RESULT_STALEMATE)
		{
			out.eval = Evaluation::fromMatePlies(currDepth, gs.st.whitesTurn);
			return true;
		}
		else
		{
			out.eval = fathom_wdl_to_eval(TB_GET_WDL(tb_ret));	
		}

		//TB_GET_FROM, TB_GET_TO, TB_GET_PROMOTES, TB_GET_EP
		int sqFrom = TB_GET_FROM(tb_ret);
		int sqTo = TB_GET_TO(tb_ret);

		Square from(sqFrom % 8, 7 - sqFrom / 8);
		Square to(sqTo % 8, 7 - sqTo / 8);
		out.bestMove = Move(from, to, MoveType::MOVE_TO_SQUARE);
		if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_QUEEN) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_QUEEN;
		if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_ROOK) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_ROOK;
		if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_BISHOP) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_BISHOP;
		if (TB_GET_PROMOTES(tb_ret) == TB_PROMOTES_KNIGHT) out.bestMove.type = MoveType::MOVE_AND_PROMOTE_TO_KNIGHT;
		return true;
	}
	else
	{
		tb_ret = tb_probe_wdl(white, black, kings, queens, rooks, bishops, knights, pawns, gs.st.halfmoves, 0, enpassantIndex, gs.st.whitesTurn);
		if (tb_ret == TB_RESULT_FAILED) return false;
		out.eval = fathom_wdl_to_eval(TB_GET_WDL(tb_ret));
		return true;
	}
}

Search::Search(GameState& gameState) : gs(gameState)
{
}
