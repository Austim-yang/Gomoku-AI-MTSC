#pragma once

#include "Bitboard.h"
#include <atomic>
#include <bitset>
#include <chrono>
#include <memory>
#include <mutex>
#include <vector>

class MCTS_AI;

class MCTSNode {
public:
  MCTSNode(const Bitboard &board, Player player, MCTSNode *parent = nullptr,
           std::pair<int, int> move = {-1, -1});

  bool isFullyExpanded() const { return untriedMoves.none(); }
  bool isTerminal() const;

  // UCT (Upper Confidence Bound for Trees) 算法选择最佳子节点
  MCTSNode *selectChild();
  MCTSNode *selectChild_NoLock() const;

  // 扩展一个新的子节点
  MCTSNode *expand();
  void expandAllChildren();
  // 模拟 (Rollout) - 快速下棋直到游戏结束
  double simulate();

  void applyVirtualLoss();
  void revertVirtualLoss(double realResult);
  std::mutex mtx; // !! 关键: 保护节点的线程安全

  friend class MCTS_AI;

private:
  Bitboard boardState;      // 当前节点代表的棋盘状态
  Player playerToMove;      // 轮到谁下
  std::pair<int, int> move; // 导致这个状态的移动

  MCTSNode *parent;
  std::vector<std::unique_ptr<MCTSNode>> children;

  std::bitset<BOARD_AREA> untriedMoves;

  std::atomic<int> visits;
  std::atomic<double> score;

  bool terminal;
};

class MCTS_AI {
public:
  MCTS_AI(int numThreads, std::chrono::milliseconds timeLimit);

  // AI 入口: 寻找最佳落子
  std::pair<int, int> findBestMove(const Bitboard &currentBoard,
                                   Player aiPlayer);

private:
  void searchThread(MCTSNode *root, Player aiPlayer, std::atomic<bool> &stop);

  int numThreads;
  std::chrono::milliseconds timeLimit;
  double uctK; // UCT 的探索常数
};