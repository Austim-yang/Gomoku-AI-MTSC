#pragma once

#include "Bitboard.h"  //
#include "Constants.h" //

namespace Heuristics {

extern const double SCORE_FIVE;
extern const double SCORE_LIVE_FOUR;
extern const double SCORE_LIVE_THREE;

double evaluateLine(uint64_t player_line, uint64_t opponent_line,
                    int line_length);
/**
 * @brief 评估整个棋盘
 * @param board 要评估的棋盘
 * @param perspectivePlayer 从哪个玩家的视角评估 (AI 玩家)
 * @return 原始启发式分数
 */
double evaluateBoard(const Bitboard &board, Player perspectivePlayer);

} // namespace Heuristics