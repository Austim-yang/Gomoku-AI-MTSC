#pragma once

#include "Bitboard.h"
#include <algorithm>
#include <atomic>
#include <bitset>
#include <chrono>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>
#include <vector>

class MCTS_AI;

struct TTEntry {
  std::atomic<int> visits{0};
  std::atomic<double> score{0.0};
};

class ConcurrentTT {
public:
  ConcurrentTT(size_t numShards = 1024) : shards(numShards) {}

  TTEntry *find(uint64_t hash) {
    Shard &shard = getShard(hash);
    std::shared_lock<std::shared_mutex> lock(shard.mtx); // 读锁
    auto it = shard.map.find(hash);
    if (it != shard.map.end()) {
      return &(it->second);
    }
    return nullptr;
  }

  void update(uint64_t hash, int final_visits, double final_score) {
    Shard &shard = getShard(hash);
    std::unique_lock<std::shared_mutex> lock(shard.mtx); // 写锁

    shard.map[hash].visits.store(final_visits, std::memory_order_relaxed);
    shard.map[hash].score.store(final_score, std::memory_order_relaxed);
  }

  void clear() {
    for (auto &shard : shards) {
      // 获取写锁
      std::unique_lock<std::shared_mutex> lock(shard.mtx);
      shard.map.clear();
    }
  }

private:
  struct Shard {
    std::unordered_map<uint64_t, TTEntry> map;
    mutable std::shared_mutex mtx; // 允许并发读
  };

  std::vector<Shard> shards;

  Shard &getShard(uint64_t hash) { return shards[hash % shards.size()]; }
};

class MCTSNode {
public:
  MCTSNode(const Bitboard &board, Player player, ConcurrentTT &tt,
           MCTSNode *parent = nullptr, std::pair<int, int> move = {-1, -1});

  bool isFullyExpanded() const { return untriedMoves.none(); }
  bool isTerminal() const;

  // UCT (Upper Confidence Bound for Trees) 算法选择最佳子节点
  MCTSNode *selectChild();
  MCTSNode *selectChild_NoLock() const;

  // 扩展一个新的子节点
  MCTSNode *expand(ConcurrentTT &tt);
  void expandAllChildren(ConcurrentTT &tt);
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

  void setTimeLimit(std::chrono::milliseconds time) { timeLimit = time; }

  void setNumThreads(int num) {
    numThreads = std::max(1, num);
  }

  void clearTT();

private:
  void searchThread(MCTSNode *root, Player aiPlayer, std::atomic<bool> &stop);

  int numThreads;
  std::chrono::milliseconds timeLimit;
  double uctK; // UCT 的探索常数

  std::unique_ptr<ConcurrentTT> tt;
};