#undef min
#undef max
#include <iostream>
#include <string>
#include <sstream>
#include <array>
#include <assert.h>
#include <vector>
#include <optional>
#include <unordered_map>
#include <random>
#include <fstream>

#include "globals.h"

#include <tbprobe.h>

#include "GameState.h"
#include "Piece.h"
#include "BoardView.h"


#ifndef NOGUI
#include <SDL3/SDL.h>
#include <SDL3/SDL_image.h>
#pragma comment(lib,"SDL3.lib")
#pragma comment(lib,"SDL3_image.lib")
#undef main
#endif

#include <string_view>
#include "TraductusException.h" 
#include "GUI_Game.h"

#include "Process.h"
#include "Search.h"
#include "../lib/stockfish_nnue_probe/probe.h"
#include "UCI.h"

#include <thread>

struct Sentinel
{
	~Sentinel()
	{
		tb_free();
	}
};

std::wstring extendAsciiStr(const std::string& s)
{
	std::wstring ret;
	for (auto& it : s) ret.push_back(it);
	return ret;
}

Globals globals;
int main(int argc, char** argv)
{
	try
	{
		UCI uci;
		std::cout << "Traductus Chess engine.\n";
		Stockfish::Probe::init("nn-b1a57edbea57.nnue", "nn-baff1ede1f90.nnue");
		globals.init();
		Sentinel tablebaseNannyDontRemoveMe;
		bool tablebaseLoaded = [&]()
			{
				const char* tableBasePath = getenv("TRADUCTUS_ENDGAME_TABLES_PATH");
				if (!tableBasePath) { std::cerr << "TRADUCTUS_ENDGAME_TABLES_PATH environment variable not found" << "\n"; return false; }
				if (!tb_init(tableBasePath) || TB_LARGEST < 3) return false;
				return true;
			}();
		if (tablebaseLoaded) std::cout << "Successfully loaded endgame tablebases for up to " << TB_LARGEST << " pieces.\n";
		else std::cerr << "Failed to initialize endgame tablebases from default path.\nTablebase probing will be disabled until UCI option SyzygyPath is set to valid Syzygy tablebase path.\n";

#ifdef UCI_ONLY
		uci.enter();
		return 0;
#else

		std::string line;
		while (true)
		{
			std::cout << "Input a command:\n" <<
				"uci - start the engine in UCI mode\n" <<
				"fen [FEN string] - launch GUI and import a position from FEN string. Engine will be disabled, but can be reenabled manually.\n" <<
				"help - displays this message again\n" <<
				"Other inputs will launch GUI, allowing you to play vs the engine from standard chess starting position.\n" <<
				"Your input: ";

			std::getline(std::cin, line);
			if (line != "help") break;
		}
		if (line == "uci")
		{
			uci.enter();
			return 0;
		}
#endif //UCI_ONLY
#ifndef NOGUI
#ifndef UCI_ONLY
		std::cout << "Lanching GUI...\n";

		SDL_Window* wnd;
		SDL_Renderer* rend;
		int w = 1080, h = 1080;
		SDL_CreateWindowAndRenderer("Traductus the Chess Engine", w, h, 0, &wnd, &rend);
		SDL_SetRenderVSync(rend, 1);
		globals.initGUI(rend);
		SDL_SetRenderDrawBlendMode(rend, SDL_BLENDMODE_BLEND);

		std::optional<GUI_Game> guiGameInProgress = GUI_Game(rend, w, h);
		if (line.substr(0, 3) == "fen")
		{
			std::cout << "Inputting FEN...\n";
			guiGameInProgress->loadFEN(line.substr(4));
			guiGameInProgress->engineEnabled = false;
		}


		while (true)
		{
			SDL_Event event;
			while (SDL_PollEvent(&event))
			{
				if (guiGameInProgress) guiGameInProgress->handleEvent(event);
			}

			SDL_SetRenderDrawColor(rend, 0, 0, 0, 255);
			SDL_RenderClear(rend);
			if (guiGameInProgress)
			{
				guiGameInProgress->update();
				guiGameInProgress->draw();
			}
			SDL_RenderPresent(rend);
		}

		//auto legal = state.getAllLegalMoves();
		return 0;
#endif //UCI_ONLY
#endif //NOGUI
	}
	catch (const TraductusException& e)
	{
		std::cerr << e.asString() << "\n";
		return -1;
	}
	catch (const std::exception& e)
	{
		std::cerr << "std exception: " << e.what() << "\n";
		return -1;
	}
}