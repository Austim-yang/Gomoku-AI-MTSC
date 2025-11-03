#pragma once

// 棋盘大小 (15x15)
constexpr int BOARD_SIZE = 15;
// 胜利需要的棋子数
constexpr int WIN_CONDITION = 5;

// 棋盘格子状态
enum class Player : int {
  EMPTY = 0,
  PLAYER_BLACK = 1, 
  PLAYER_WHITE = 2
};