#pragma once

#include "Constants.h"
#include <bitset>
#include <cstdint>
#include <utility> // for std::pair
#include <vector>


constexpr int BOARD_AREA = BOARD_SIZE * BOARD_SIZE;

class Bitboard {
public:
  Bitboard();

  // 尝试在 (x, y) 处为 'player' 落子
  bool makeMove(int x, int y, Player player);

  // 检查最后一步棋 (lastX, lastY) 是否导致 'player' 胜利
  bool checkWin(int lastX, int lastY, Player player) const;

  // 获取所有合法的（空的）落子位置
  std::vector<std::pair<int, int>> getValidMoves() const;

  // 获取棋盘上 (x, y) 处是哪个玩家
  Player getPlayer(int x, int y) const;

  // 检查是否平局 (棋盘满了)
  bool isDraw() const;

  // 重置棋盘
  void reset();

  // 复制一份棋盘状态 (MCTS 模拟时需要)
  Bitboard clone() const;

  uint64_t getHash() const { return currentHash; }
  double getHeuristicScore() const { return currentHeuristicScore; }

  const std::bitset<BOARD_AREA> &getValidMovesBitset() const {
    return validMovesBitset;
  }

private:
  // 将 (x, y) 转换为 bitset 的索引
  inline int getIndex(int x, int y) const { return y * BOARD_SIZE + x; }
  bool hasNeighbor(int x, int y) const;
  int getNeighborRadius() const;
  // 检查 (x, y) 是否在棋盘内
  bool isValid(int x, int y) const;

  // 检查在 (x, y) 处是否可以落子
  bool isEmpty(int x, int y) const;

  // 检查指定方向上的连子数
  int checkDirection(int x, int y, int dx, int dy, Player player) const;
  double getLinesScoreAt(int x, int y) const;

  std::bitset<BOARD_AREA> boards[3]; // 0: EMPTY, 1: BLACK, 2: WHITE
  int moveCount;

  uint64_t currentHash;         // <--- Zobrist 哈希值
  Player currentPlayerForHash;
  double currentHeuristicScore; // <--- 增量更新的分数
  std::bitset<BOARD_AREA> validMovesBitset;
};