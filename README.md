# Traductus Chess
UCI-protocol chess engine with built-in basic GUI (only for purposes of playing against the engine), written in C++ (C++20 standard). Currently, only Windows is supported.

## Run instructions for the users
Releases page has version archive attached to every release. Each release includes an archive containing the available build variants (SSE2, AVX2, AVX512, and UCI-only builds).

You can use full version with no special instuction-set optimizations as general one-size-fits-all. However, due to current NNUE's computational cost, AVX2 and AVX512 versions may have significantly better performance and slightly better playing strength. 

Versions compiled with GUI require SDL3 DLLs and chess piece textures, which are all included in the release archives. UCI-only version exe's are standalone and don't need any external libraries. You do not need to provide or keep around any NNUE files, they are embedded into executables.

You may need to install Microsoft Visual C++ redistributables for both GUI and UCI only versions.

## Compilation instructions
- Open Traductus Chess Engine.slnx in Microsoft Visual Studio 2026. Visual Studio 2022 may also work, but has not been tested.
- Select a configuration you want
- If you want to compile with GUI support: download SDL3 development version, go into Traductus Chess Engine project settings, set C++ "Additional Include Directories" and Linker "Additional Library Directories". UCI only version should be able to work as-is without needing this
- Compile. Note that due to very rudimentary way of NNUE embedding (one huge string literal directly in source files), the compiler will need a lot of memory or may run into literal size limitations. LLVM toolchain + VS 2026 is the environment used for development and should work for you too, with RAM usage for clang-cl peaking at 4 GB. Despite the embeding method being blunt, it should be very portable and not need any external tools.

# Features
- Basic UCI support, allowing it to be used in any external GUIs, tools or tournament runners that support UCI
- Basic GUI (if compiled or using binary with GUI support) and ability to play against the engine
- Engine is rated 1985 rating (vs UCI limited Elo engines) according to [in-house strength testing](Strength%20testing%20results.md).
- Engine manages its time automatically (if time limit is provided) or uses predefined fallback search limitations if it's not.
- Syzygy endgame tablebases support (provide path by either defining `TRADUCTUS_ENDGAME_TABLES_PATH` environment variable or set it via UCI `SyzygyPath` option)
- Engine currently has no built-in opening books or tablebases.

# Other
[Lichess bot account of the engine](https://lichess.org/@/Traductus_Chess_Bot). Please note that Lichess bot may run prerelease versions that do not match the latest release's strength.