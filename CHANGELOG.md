# Changelog

## v0.7: Whale (Jan 1, 2027)
### Engine
- Replaced the handcrafted evaluation function with a non-incremental SFNNv8 NNUE network. Although this significantly reduces search speed (~10-15x less NPS), the improved evaluation quality more than compensates, resulting in a substantial overall playing-strength increase. Incremental NNUE evaluation may be implemented in a future release.
- Retained the handcrafted evaluation for quiet-move ordering, where its low computational cost and slightly better ordering quality make it more effective than NNUE-based ordering or omitting immediate-evaluation sorting altogether.
- Implemented pondering and UCI option (`Ponder`) to enable it. Pondering is disabled by default.
- Fallback move (first legal move in the legal move list, if it exists) is now assigned to node's bestmove output at the start of it's search. This should stop previously occuring illegal move output and forfeits caused by that.
- Moves with type `INVALID_MOVE` (usually uninitialized or empty moves (not to be confused with null moves)) are now serialized to `0000` for UCI output instead of random/garbage coordinates (e.g `a8a8` due to having src/dst squares with index 0)
- Fixed logically inconsistent soft deadline check during search. Previously, the soft deadline was compared to `search start time + expected next iteration time` instead of `now + expected next iteration time`, making soft deadline less restrictive than intended.
- Reduced null move pruning window from 1 pawn to 0.01 pawns

### UCI
- Added non-standard `fen` command to UCI mode: displays FEN string of currently present UCI position (useful for getting resulting position after many moves have been applied)
- Added UCI option `Clear Hash`: clears the transposition table.
- Added support for the movetime parameter in the UCI `go` command. When specified, movetime takes precedence over other time controls.
- Deadline durations and progress are now outputed in UCI info strings while searching
- Added `Move Overhead` UCI setting

### General
- Removed exam mode

## v0.6: Tiger (Dec 28, 2026)
### Engine
- Added Null move pruning and UCI option to enable/disable it
- Replaced extensions on captures and promotions with quiescence search
- Increased transposition table stored hash to 48 bits, up from 32 (this may provide more resistance to collisions, but lower bits of the hash are already in the bucket index, so the actual stored capacity had only increased from ~54-56 bits (for 4-16M entry table) to full 64 bits). This change doesn't increase TT entry size due to it using previously empty padding bytes.
- Added a workaround for illegal move output: searches that returned moves illegal in root position are not committed to output
- Some move generation optimizations resulting in ~2x NPS improvement. Other changes in search reduce searched node count, making depths 9-12 feasible

### GUI
- Engine's search now uses 5 sec soft/15 sec hard deadlines instead of fixed depth

## v0.5: Fox (Dec 18, 2026)

### Engine
- Added transposition table, iterative deepening, time management, MVV-LVA heuristic, move ordering is now TT best move > promotions > checks > MVV-LVA > other moves
- Added search extensions on checks, promotions and captures, limited to not go beyond ~+5 plies to base depth
- Now outputs principal variation while searching
- Endgame tablebases are now polled not only at root nodes, but on all child nodes too (only WDL is polled for children)
- Added ability to define limits for search: fixed depth, node budget, soft and hard time deadlines. These can be defined simultaneously and the first encountered limit will interrupt the search. Soft deadline will not start a next depth iteration if it expects the search to exceed it, hard deadline forcibly interrupts current search and returns the last finished iteration. If no limits are set, soft deadline of 10 sec and hard deadline of 30 sec will be used as fallback.
- Evaluation function changed: buggy mobility bonus replaced by incentive for having more attacked squares, defending allies and attacking enemies
- Default tablebase path environment variable changed to `TRADUCTUS_ENDGAME_TABLES_PATH`
### UCI
- UCI mode now always starts the game with game set up to starting position (good for quick debugging)
- Removed default depth
- Now supports `wtime`, `btime`, `winc`, `binc` parameters in `go` and sets up search time deadlines according to them. Soft deadline is set to `t/10 + inc/2`, hard - to `t/4 + inc/2`, where `t` is the current team to move's remaining time, and `inc` is increment per turn for this team
- Now supports `setoption` command, allowing to set tablebase path `SyzygyPath` and hash table size `Hash`. Please note that the command names are case sensitive, this may change it in the future
### GUI
- Added takebacks (press R to takeback one full move)
- Default search depth changed to 7, 2 in debug mode
### Project
- Project name and identity changed from Bondcat to Traductus (name changed to avoid confusion with Bobcat, other chess engine)
- Added exam mode: now can run Stockfish and Traductus on identical positions, compare Stockfish's evaluations and WDL scores and note the differences to CSV. This is not meant to be used by users, but it isn't locked down. You will need to create `TRADUCTUS_EXAM_STOCKFISH_EXE_PATH` environment variable pointing to Stockfish exe for it to work
- Added `NOGUI` and `UCI_ONLY` compile options (preprocessor macros disabling GUI and non-UCI parts), RelClang AVX2 UCI Only config
- 3rd party library SDL3 is no longer required if project is compiled with no GUI


## v0.4.2: Kestrel Reinvigorated (Dec 5, 2026)
- Clang release config now works properly, allowing another ~1.4-1.5x speedup vs MSVC
- Added RelClang AVX2 and AVX512 configs
- Fixed wrong alpha update causing alpha-beta pruning being less effective than it could be
- Each node now sorts its legal moves by immediate evaluation, making better move ordering for alpha-beta pruning
- UCI and GUI default depth increased to 6
- Fixed derived data copying in game status update
- Enabled multicore compilation in all configs
- Evaluation changed: added pawn value adjustments depending on pawn's advancement, added bishop pair bonus
- GUI window is now square (removed useless empty space on the right)

In total, all performance, compiler and pruning enhancements make the engine ~5x faster at same depth vs v0.4, making depths 7 and 8 feasible
## v0.4: Kestrel (Nov 23, 2026)
### General
- Internal architecture changed to bitboards and bit ray casting for obstruction checks resulting in ~35-40x speedup at same depth compared to v0.3.
- Fixed en passant and castling rights not being considered for 3-fold repetition
- Fixed search not terminating on encountering 50 move rule draw
- Default search depth changed to 5 in both UCI and GUI modes
- Added FEN mode, imports position from a FEN string and disables the engine

### UCI
- Added output of search time to info string
- Outputs more details when inputted invalid move

### GUI
- Added full game output in algebraic notation after each move, importable to many other chess tools
- Press H to show squares currently attacked by the enemy
- Engine can now play as any team (T toggles the team) and be disabled mid-game (E)

## v0.3: Bee (Nov 16, 2026)
### Features
#### General
- Alpha-beta pruning, negamax, performance optimizations allowing depths 4 and 5 to be feasible.
- Default depth for GUI/UCI changed from 3/3 to 4/5
- Changed promotion consideration to highest value first (usually only makes difference when promoted pawn is immediately captured, previous versions chose Knight promotion in this case, can matter if opponent blunders and doesn't capture the promoted pawn). Engine will still underpromote if it sees a stalemate threat
- Changed to move applications and rollbacks instead of full-state copies, but board is still copied for now
- Mate evaluation now uses large value (~10000 pawns, +- ply count factor) instead of INFINITY (engine now tries to mate faster or drag out being mated, also fixes various with moves not recording due to INF vs INF comparison returning false) 
- Search now properly stops on encountering checkmate or draw (such branches' results return to parents immediately instead of searching deeper fruitlessly)
- Project name and identity changed to Bondcat

#### UCI
- Mate-in score display
- Search depth display

### Bugfixes
#### General
- Fixed convention disagreement with Fathom on endgame tablebase lookups causing illegal moves output
- Fixed endgame tablebase evaluation score outputting garbage values, now shows WDL score probed from tables
- Fixed engine returning garbage or random moves if checkmate is unavoidable (previously this could happen no matter the team, meaning engine could drag out delivering mate-in-1 by hundreds of moves)
#### UCI
- Fixed FEN string input failing due to bug
#### GUI
- Fixed funky castling (previously could castle you wrong way), now can also castle by "moving" rook to king, not just king to rook
- Fixed game state not being checked after black's move

## v0.2: Ant (Nov 11, 2026)
### Features
#### General
- Endgame tablebase probing (optional, define `BONDCAT_ENDGAME_TABLES_PATH` to Syzygy tablebases folder, both DTZ and WDL required). If path is inaccessible or tablebases not present, this feature is disabled.
- Added 3-fold and 50-move rule draw detection
- Evaluation function now also increases by 0.02 for every legal move in position
#### UCI
- Added search stats display
#### Bugfixes
- Fixed wrong checkmate detection
- Fixed king sometimes moving illegally
- Fixed crashing on UCI castling

## v0.1.1: Newborn (Nov 8, 2026)
Initial v0.1 release crashed when receiving castling move in UCI mode. v0.1.1 release fixes that bug. v0.1 is first initial release than knows basic rules and can participate in UCI tournaments, performs minimax search with simple 1/3/3.1/5/9 piece value counting evaluation function.