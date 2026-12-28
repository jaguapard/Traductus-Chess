# Strength testing results

# TLDR
At 120+1 time controls:

|Version|Approx rating|
|---|---|
|v0.6|1985|
|v0.5|1540|
|v0.4.2 (depth 6)|1355|
|v0.4 (depth 5)|1174|
|v0.3 (depth 3)|761|
|v0.2 (depth 2)|550|
|v0.1.1 (depth 2)|416|


# Details
Tournaments ran in Lucas Chess.
- 120 seconds initial time, 1 second increment
- Versions without time management (before v0.5) use max fixed depth that does not worsen their results due to losses on time
- No ponder unless stated otherwise
- 5-man EGTB (Syzygy) for Traductus, but not opponents.
- 32 MB hash
- Norman Pollock database, GMOpenings books both checked in tournament settings
- UCI strength limited engines
- Threads set to 1 for all engines unless stated otherwise
- Null move pruning enabled unless stated otherwise
- AVX512 versions used for Traductus where available.
- Same hardware for all the competitors


In the tables below, all opponent results are reported from the opponent's perspective. For example, a score of 70% with 80 wins means that the opponent scored 70% against tested Traductus version and won 80 games.

The White and Black columns represent results obtained when playing each respective color. Traductus's overall results are shown separately before each table. 

The estimated rating is obtained by finding the rating at which the total expected score against all opponents matches the observed score. The equation is solved numerically using the bisection method. In other words:
```
p = (R_opponent_i - R_engine)/400
E_i = 1/(1 + 10 ** p) # expected score against opponent i
# find R_engine such that:
# sum over i [(number of games vs opponent i) * E_i] = sum over i [ scored points against opponent i ]
```

<details>
<summary>Self-play results</summary>
Note that this results are not consistent with strength testing against other engines (new version tends to overperform the old one from what estimated rating difference would suggest). The self-play results were not used for rating estimations.

Successor testing:

|Version 1|Version 2|v2 W|v2 D|v2 L|v2 %|v2 Elo gain|
|---|---|---:|---:|---:|---:|---:|
|v0.5|v0.6|827|118|55|88.6|356|
|v0.4.2|v0.5|668|209|123|77.25|212|
|v0.4|v0.4.2|778|143|79|84.95|301|
|v0.3|v0.4|914|42|44|93.5|463|
|v0.2|v0.3|960|22|18|97.1|610|
|v0.1.1|v0.2|402|397|201|60.05|71|

Other:

|Version 1|Version 2|v2 W|v2 D|v2 L|v2 %|v2 Elo gain|
|---|---|---:|---:|---:|---:|---:|
|v0.1.1|v0.3|935|57|8|96.35|569|

</details>

# Traductus v0.6

**Traductus v0.6: estimated rating: 1985**, score: 47.8%, wins: 202, draws: 122, losses: 226, W wins: 106, W draws: 61, W losses: 108, B wins: 96, B draws: 61, B losses: 118, games: 550. Lucas Chess R 6.3.2.

| Opponent | Score% | Wins | Draws | Losses | W Wins | W Draws | W Losses | B Wins | B Draws | B Losses | Games |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Cheng 4.41 (2000) | 95.0 | 45 | 5 | 0 | 24 | 1 | 0 | 21 | 4 | 0 | 50 |
| Amyan 1.72 (2000) | 83.0 | 38 | 7 | 5 | 19 | 5 | 1 | 19 | 2 | 4 | 50 |
| Rhetoric 1.4.3 (2000) | 65.0 | 24 | 17 | 9 | 14 | 9 | 2 | 10 | 8 | 7 | 50 |
| Rybka 2.3.2a 32-bit (2000) | 61.0 | 24 | 13 | 13 | 12 | 4 | 9 | 12 | 9 | 4 | 50 |
| Texel 1.08 64bit (2000) | 60.0 | 22 | 16 | 12 | 8 | 8 | 9 | 14 | 8 | 3 | 50 |
| K30 1.0.1 (2000) | 59.0 | 23 | 13 | 14 | 13 | 8 | 4 | 10 | 5 | 10 | 50 |
| Greko 12.9 (2000) | 45.0 | 16 | 13 | 21 | 9 | 8 | 8 | 7 | 5 | 13 | 50 |
| Ufim 8.02 (2000) | 45.0 | 15 | 15 | 20 | 9 | 7 | 9 | 6 | 8 | 11 | 50 |
| Stockfish 19 (2000) | 33.0 | 13 | 7 | 30 | 7 | 3 | 15 | 6 | 4 | 15 | 50 |
| Patricia 4 v2 (2000) | 16.0 | 5 | 6 | 39 | 3 | 2 | 20 | 2 | 4 | 19 | 50 |
| Hamsters 0.5 (2000) | 12.0 | 1 | 10 | 39 | 0 | 6 | 19 | 1 | 4 | 20 | 50 |

## Traductus v0.5
**Traductus v0.5: estimated rating: 1540**, score: 43.2%, wins: 191, draws: 93, losses: 266, W wins: 103, W draws: 49, W losses: 123, B wins: 88, B draws: 44, B losses: 143, games: 550. Lucas Chess R 6.3.2.

| Opponent | Score% | Wins | Draws | Losses | W Wins | W Draws | W Losses | B Wins | B Draws | B Losses | Games |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Cheng 4.41 (1600) | 86.0 | 39 | 8 | 3 | 18 | 4 | 3 | 21 | 4 | 0 | 50 |
| K30 1.0.1 (1600) | 86.0 | 39 | 8 | 3 | 21 | 3 | 1 | 18 | 5 | 2 | 50 |
| Greko 12.9 (1600) | 78.0 | 36 | 6 | 8 | 20 | 2 | 3 | 16 | 4 | 5 | 50 |
| Amyan 1.72 (1600) | 77.0 | 35 | 7 | 8 | 20 | 3 | 2 | 15 | 4 | 6 | 50 |
| Hamsters 0.5 (1600) | 62.0 | 24 | 14 | 12 | 14 | 8 | 3 | 10 | 6 | 9 | 50 |
| Rybka 2.3.2a 32 bit (1600) | 61.0 | 25 | 11 | 14 | 14 | 6 | 5 | 11 | 5 | 9 | 50 |
| Rhetoric 1.4.3 (1600) | 50.0 | 19 | 12 | 19 | 11 | 4 | 10 | 8 | 8 | 9 | 50 |
| Ufim 8.02 (1600) | 48.0 | 19 | 10 | 21 | 9 | 5 | 11 | 10 | 5 | 10 | 50 |
| Stockfish 19 (1600) | 39.0 | 17 | 5 | 28 | 9 | 3 | 13 | 8 | 2 | 15 | 50 |
| Texel 1.08 64bit (1600) | 24.0 | 8 | 8 | 34 | 4 | 5 | 16 | 4 | 3 | 18 | 50 |
| Patricia 4 v2 (1600) | 14.0 | 5 | 4 | 41 | 3 | 1 | 21 | 2 | 3 | 20 | 50 |

## Traductus v0.4.2
This version has no automatic time management and was constrained to depth 6 to not lose on time. Depth 7 was worse at 41.2% with many losses on time.

**Traductus v0.4.2 (depth 6): estimated rating: 1355**, score: 57.9%, wins: 219, draws: 83, losses: 148, W wins: 111, W draws: 50, W losses: 64, B wins: 108, B draws: 33, B losses: 84, games: 450. Lucas Chess R 6.3.2.

Despite lacking time management, this version is less vulnerable to leaving a lot of time on the table since its search time variance is much lower than that of v0.3.

| Opponent | Score% | Wins | Draws | Losses | W Wins | W Draws | W Losses | B Wins | B Draws | B Losses | Games |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Hamsters 0.5 (1300) | 87.0 | 38 | 11 | 1 | 19 | 5 | 1 | 19 | 6 | 0 | 50 |
| Amyan 1.72 (1300) | 60.0 | 23 | 14 | 13 | 13 | 7 | 5 | 10 | 7 | 8 | 50 |
| K30 1.0.1 (1300) | 53.0 | 22 | 9 | 19 | 14 | 4 | 7 | 8 | 5 | 12 | 50 |
| Rybka 2.3.2a 32-bit (1300) | 51.0 | 21 | 9 | 20 | 11 | 6 | 8 | 10 | 3 | 12 | 50 |
| Ufim 8.02 (1300) | 46.0 | 18 | 10 | 22 | 9 | 4 | 12 | 9 | 6 | 10 | 50 |
| Rhetoric 1.4.3 (1300) | 41.0 | 15 | 11 | 24 | 10 | 3 | 12 | 5 | 8 | 12 | 50 |
| Cheng 4.41 (1300) | 18.0 | 4 | 10 | 36 | 3 | 3 | 19 | 1 | 7 | 17 | 50 |
| Texel 1.08 64bit (1300) | 16.0 | 4 | 8 | 38 | 3 | 1 | 21 | 1 | 7 | 17 | 50 |
| Patricia 4 v2 (1300) | 7.0 | 3 | 1 | 46 | 2 | 0 | 23 | 1 | 1 | 23 | 50 |

## Traductus v0.4
This version has no automatic time management and was constrained to depth 5 to not lose on time. Depth 6 was worse due to losses on time.

**Traductus v0.4 (depth 5): estimated rating: 1174**, score: 32.7%, wins: 126, draws: 42, losses: 282, W wins: 56, W draws: 23, W losses: 146, B wins: 70, B draws: 19, B losses: 136, games: 450. Lucas Chess R 6.3.2.

Despite lacking time management, this version is less vulnerable to leaving a lot of time on the table since its search time variance is much lower than that of v0.3.

| Opponent | Score% | Wins | Draws | Losses | W Wins | W Draws | W Losses | B Wins | B Draws | B Losses | Games |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Hamsters 0.5 (1300) | 95.0 | 46 | 3 | 1 | 23 | 1 | 1 | 23 | 2 | 0 | 50 |
| Amyan 1.72 (1300) | 92.0 | 44 | 4 | 2 | 23 | 1 | 1 | 21 | 3 | 1 | 50 |
| Ufim 8.02 (1300) | 80.0 | 38 | 4 | 8 | 19 | 1 | 5 | 19 | 3 | 3 | 50 |
| K30 1.0.1 (1300) | 79.0 | 38 | 3 | 9 | 18 | 2 | 5 | 20 | 1 | 4 | 50 |
| Rhetoric 1.4.3 (1300) | 78.0 | 36 | 6 | 8 | 17 | 3 | 5 | 19 | 3 | 3 | 50 |
| Rybka 2.3.2a 32-bit (1300) | 73.0 | 34 | 5 | 11 | 16 | 1 | 8 | 18 | 4 | 3 | 50 |
| Cheng 4.41 (1300) | 48.0 | 20 | 8 | 22 | 9 | 4 | 12 | 11 | 4 | 10 | 50 |
| Texel 1.08 64bit (1300) | 45.0 | 20 | 5 | 25 | 10 | 5 | 10 | 10 | 0 | 15 | 50 |
| Patricia 4 v2 (1300) | 16.0 | 6 | 4 | 40 | 1 | 1 | 23 | 5 | 3 | 17 | 50 |

## Traductus v0.3

**Traductus v0.3 (depth 3): estimated rating: 761**, score: 67.7%, wins: 297, draws: 56, losses: 127, W wins: 151, W draws: 28, W losses: 61, B wins: 146, B draws: 28, B losses: 66, games: 480. Lucas Chess R 6.3.2.

This version is unable to use it's allocated time efficiently, depth 3 plays very fast, leaving a lot of time unused, but depth 4 flags a lot.

| Opponent | Score% | Wins | Draws | Losses | W Wins | W Draws | W Losses | B Wins | B Draws | B Losses | Games |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| K30 1.0.1 (700) | 52.5 | 23 | 17 | 20 | 12 | 10 | 8 | 11 | 7 | 12 | 60 |
| Patricia 4 v2 (700) | 43.3 | 24 | 4 | 32 | 12 | 2 | 16 | 12 | 2 | 16 | 60 |
| Patricia 4 v2 (500) | 40.0 | 23 | 2 | 35 | 12 | 0 | 18 | 11 | 2 | 17 | 60 |
| K30 1.0.1 (500) | 38.3 | 16 | 14 | 30 | 11 | 7 | 12 | 5 | 7 | 18 | 60 |
| K30 1.0.1 (600) | 33.3 | 15 | 10 | 35 | 6 | 5 | 19 | 9 | 5 | 16 | 60 |
| Patricia 4 v2 (600) | 32.5 | 19 | 1 | 40 | 10 | 0 | 20 | 9 | 1 | 20 | 60 |
| Texel 1.08 64bit (700) | 10.0 | 4 | 4 | 52 | 2 | 3 | 25 | 2 | 1 | 27 | 60 |
| Ufim 8.02 (700) | 8.3 | 3 | 4 | 53 | 1 | 1 | 28 | 2 | 3 | 25 | 60 |

## Traductus v0.2

**Traductus v0.2 (depth 2): estimated rating: 550**, score: 39.9%, wins: 159, draws: 65, losses: 256, W wins: 84, W draws: 27, W losses: 129, B wins: 75, B draws: 38, B losses: 127, games: 480. Lucas Chess R 6.3.2.

This version fails to import FEN positions, which is a requirement to use Norman Pollock's database. Thus, it uses only GMOpenings book positions provided by Lucas Chess

This version is unable to use it's allocated time efficiently, depth 2 plays very fast, leaving a lot of time unused, but depth 3 flags a lot.

| Opponent | Score% | Wins | Draws | Losses | W Wins | W Draws | W Losses | B Wins | B Draws | B Losses | Games |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| K30 1.0.1 (700) | 86.7 | 49 | 6 | 5 | 23 | 5 | 2 | 26 | 1 | 3 | 60 |
| K30 1.0.1 (500) | 79.2 | 44 | 7 | 9 | 17 | 5 | 8 | 27 | 2 | 1 | 60 |
| K30 1.0.1 (600) | 70.0 | 39 | 6 | 15 | 16 | 4 | 10 | 23 | 2 | 5 | 60 |
| Patricia 4 v2 (600) | 61.7 | 32 | 10 | 18 | 19 | 3 | 8 | 13 | 7 | 10 | 60 |
| Patricia 4 v2 (700) | 55.0 | 28 | 10 | 22 | 16 | 7 | 7 | 12 | 3 | 15 | 60 |
| Patricia 4 v2 (500) | 51.7 | 26 | 10 | 24 | 16 | 4 | 10 | 10 | 6 | 14 | 60 |
| Texel 1.08 64bit (700) | 51.7 | 29 | 4 | 27 | 16 | 2 | 12 | 13 | 2 | 15 | 60 |
| Ufim 8.02 (700) | 25.0 | 9 | 12 | 39 | 4 | 8 | 18 | 5 | 4 | 21 | 60 |

## Traductus v0.1.1

**Traductus v0.1.1 (depth 2), estimated rating: 416**, score: 24.2%, wins: 20, draws: 192, losses: 268, W wins: 10, W draws: 93, W losses: 137, B wins: 10, B draws: 99, B losses: 131, games: 480. Lucas Chess R 6.3.2.

This version fails to import FEN positions, which is a requirement to use Norman Pollock's database. Thus, it uses only GMOpenings book positions provided by Lucas Chess

This version is unable to use it's allocated time efficiently, depth 2 plays very fast, leaving a lot of time unused, but depth 3 flags a lot.

| Opponent | Score% | Wins | Draws | Losses | W Wins | W Draws | W Losses | B Wins | B Draws | B Losses | Games |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Patricia 4 v2 (600) | 85.8 | 43 | 17 | 0 | 21 | 9 | 0 | 22 | 8 | 0 | 60 |
| K30 1.0.1 (700) | 81.7 | 38 | 22 | 0 | 18 | 12 | 0 | 20 | 10 | 0 | 60 |
| Patricia 4 v2 (500) | 80.8 | 38 | 21 | 1 | 17 | 12 | 1 | 21 | 9 | 0 | 60 |
| Patricia 4 v2 (700) | 78.3 | 34 | 26 | 0 | 19 | 11 | 0 | 15 | 15 | 0 | 60 |
| K30 1.0.1 (500) | 77.5 | 33 | 27 | 0 | 11 | 19 | 0 | 22 | 8 | 0 | 60 |
| Texel 1.08 64bit (700) | 76.7 | 35 | 22 | 3 | 19 | 9 | 2 | 16 | 13 | 1 | 60 |
| K30 1.0.1 (600) | 74.2 | 30 | 29 | 1 | 15 | 14 | 1 | 15 | 15 | 0 | 60 |
| Ufim 8.02 (700) | 51.7 | 17 | 28 | 15 | 11 | 13 | 6 | 6 | 15 | 9 | 60 |
