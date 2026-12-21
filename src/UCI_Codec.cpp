#include "UCI_Codec.h"
#include "GameState.h"
#include <sstream>
#include <map>
#include <unordered_set>
/*
struct KV_Data
{
    std::string key, value;

    static std::vector<KV_Data> extractFrom(const std::string& s, const std::unordered_set<std::string>& keys)
    {
        std::map<size_t, std::string> keyInds;
        for (auto& it : keys)
        {
            size_t n = s.find(it);
            if (n != s.npos) keyInds[n + it.length()] = it;
        }
        if (keyInds.empty()) return {};

        std::vector<KV_Data> ret;
        /*std::vector<size_t> flattenedInds = {0};
        for (auto& it : keyInds)*/ 
        //size_t startInd = 0;
/*
        for (auto it = keyInds.begin(); it != keyInds.end(); ++it)
        {
            KV_Data kv;
            size_t startInd = it->first;
            size_t endInd = ;
            auto nextIt = std::next(it);
            if (nextIt != keyInds.end())
            {
                endInd 
            }
        }
        for (auto& it : keyInds)
        {
            KV_Data kv;
            kv.key = s.substr(it.first, )
        }
    }
};
std::map<size_t, std::string> extractKeyPositions(const std::string& s, const std::unordered_set<std::string>& keys)
{
    std::map<size_t, std::string> ret;
    for (auto& it : keys)
    {
        size_t n = s.find(it);
        if (n != s.npos) ret[n] = it;
    }
    return ret;
}
*/

template<typename T>
void readIntoOptional(std::optional<T>& opt, std::stringstream& ss)
{
    T x;
    if (ss >> x) { opt = x; };
}
UCI_InfoLine::UCI_InfoLine(const std::string& s, const GameState* gs)
{
    //static const std::string keyNames[] = {"depth", "seldepth", "multipv", "cp", "mate", "nodes", "nps", "time", "pv"};
    //std::vector<std::pair<std::string, size_t>> keyInds;
    //auto keyInds = extractKeyPositions(s, { "depth", "seldepth", "multipv", "cp", "mate", "nodes", "nps", "time", "pv" });
    //size_t keyStart 
    
    std::stringstream ss(s);
    std::string line, key;
    while (ss >> key)
    {
        if (key == "depth") readIntoOptional(depth, ss);
        else if (key == "seldepth") readIntoOptional(seldepth, ss);
        else if (key == "time") readIntoOptional(time, ss);
        else if (key == "nodes") readIntoOptional(nodes, ss);
        else if (key == "hashfull") readIntoOptional(hashfull, ss);
        else if (key == "nps") readIntoOptional(nps, ss);
        else if (key == "cp") readIntoOptional(cp, ss);
        else if (key == "mate") readIntoOptional(mate, ss);
        else if (key == "multipv") readIntoOptional(multipv, ss);
        else if (key == "tbhits") readIntoOptional(tbhits, ss);
        else if (key == "string")
        {
            std::getline(ss, this->string);
            if (!this->string.empty() && this->string[0] == ' ') this->string = this->string.substr(1); //remove leading space resulting in stringstream vs line consumption
        }
        else if (key == "wdl")
        {
            std::array<uint64_t, 3> wdl;
            for (int i = 0; i < 3; ++i) ss >> wdl[i];
            this->wdl = wdl;
        }
        else if (key == "pv")
        {
            GameState gs2; //TODO: this has potential to be very slow since it copies entire state stack, including empty slots. We can pass non-const GS and alter it instead, then roll back one-by-one, but it feels wrong in this function
            if (gs) gs2 = *gs;
            std::getline(ss, line);
            std::stringstream ss2(line);
            std::string pvMoveStr;
            while (ss2 >> pvMoveStr) //still consume tokens if gs is null
            {
                if (gs)
                {
                    Move move = Move::fromUCI(pvMoveStr, gs2);
                    pv.emplace_back(move);
                    gs2.makeMove(move, false); //this can matter, since, for instance, e8g8 may encode castling OR other piece moving, it has to be inferred from context.
                }
            }
        }
    }
}

std::string UCI_InfoLine::toString() const
{
    std::stringstream ss;
    if (!string.empty()) ss << "string " << string << " ";
    if (depth) ss << "depth " << *depth << " ";
    if (seldepth) ss << "seldepth " << *seldepth << " ";
    if (multipv) ss << "multipv " << *multipv << " ";
    if (cp) ss << "score cp " << *cp << " ";
    if (mate) ss << "score mate " << *mate << " ";
    if (nodes) ss << "nodes " << *nodes << " ";
    if (qnodes) ss << "qnodes " << *qnodes << " ";
    if (nps) ss << "nps " << *nps << " ";
    if (time) ss << "time " << *time << " ";
	if (hashfull) ss << "hashfull " << *hashfull << " ";
    if (tbhits) ss << "tbhits " << *tbhits << " ";
    if (wdl) 
    {
        ss << "wdl ";
        for (int i = 0; i < 3; ++i) ss << wdl.value()[i] << " ";
    }
    if (pv.size() > 0)
    {
        ss << "pv ";
        for (auto& it : pv) ss << it.toUCI() << " ";
    }
    
    std::string s = ss.str();
    if (s.length() > 0)
    {
        if (s.back() == ' ') s.pop_back();
        return "info " + s;
    }
    return "";
}

UCI_Codec::UCI_Codec(const std::string& s, const GameState* gs)
{
    std::stringstream ss(s);
    std::string key;
    while (ss >> key)
    {
        if (key == "info")
        {
            std::string line;
            std::getline(ss, line);
            infoLines.emplace_back(line, gs);
        }
        //these should still consume tokens even if gs is null
        else if (key == "bestmove")
        {
            ss >> key;
            if (gs) bestmove = Move::fromUCI(key, *gs);
        }
        else if (key == "ponder")
        {
            ss >> key;
            if (gs) ponder = Move::fromUCI(key, *gs);
        }
    }
}

std::string UCI_Codec::toString() const
{
    std::stringstream ss;
    for (auto& l : infoLines) ss << l.toString() << "\n";
    if (bestmove) ss << "bestmove " << bestmove->toUCI() << " ";
    if (ponder) ss << "ponder " << ponder->toUCI() << " ";
    
    std::string s = ss.str();
    if (s.length() > 0 && s.back() == ' ') s.pop_back();
    return s;
}
