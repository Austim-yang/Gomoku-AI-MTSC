#pragma once

#include "Bitboard.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>
#include <vector>

class MCTS_AI;
class MCTSNode;

struct NodePoolDeleter {
  MCTS_AI *ai_owner;

  NodePoolDeleter(MCTS_AI *owner = nullptr);
  void operator()(MCTSNode *node) const;
};

using PooledNodePtr = std::unique_ptr<MCTSNode, NodePoolDeleter>;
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
  MCTSNode();
  void reset(const Bitboard &board, Player player, ConcurrentTT &tt,
             MCTSNode *parent, std::pair<int, int> move, MCTS_AI *ai_owner,
             int thread_id);

  bool isFullyExpanded() const;
  bool isTerminal() const;

  // UCT (Upper Confidence Bound for Trees) 算法选择最佳子节点
  MCTSNode *selectChild();

  // 扩展一个新的子节点
  MCTSNode *expand(ConcurrentTT &tt, int thread_id);
  void expandAllChildren(ConcurrentTT &tt, int thread_id);
  // 模拟 (Rollout) - 快速下棋直到游戏结束
  double simulate();

  void applyVirtualLoss();
  void revertVirtualLoss(double realResult);

  MCTSNode *findChildByMove(std::pair<int, int> move);
  PooledNodePtr detachChild(MCTSNode *childToDetach);
  friend class MCTS_AI;
  friend struct NodePoolDeleter;

private:
  Bitboard boardState;      // 当前节点代表的棋盘状态
  Player playerToMove;      // 轮到谁下
  std::pair<int, int> move; // 导致这个状态的移动

  MCTSNode *parent;
  std::vector<PooledNodePtr> children;
  mutable std::mutex expandMtx;
  mutable std::shared_mutex childrenMtx;

  std::vector<int> untriedMoveIndices;
  std::atomic<int> visits;
  std::atomic<double> score;
  std::atomic<double> exploitationScore;

  bool terminal;
  MCTS_AI *ai_owner;
  int thread_id;
};

class MCTS_AI {
public:
  MCTS_AI(std::chrono::milliseconds timeLimit,
          std::shared_ptr<ConcurrentTT> sharedTT, int maxThreads);
  ~MCTS_AI();
  // AI 入口: 寻找最佳落子
  std::pair<int, int> findBestMove(const Bitboard &currentBoard,
                                   Player aiPlayer,
                                   std::pair<int, int> opponentLastMove);

  void setTimeLimit(std::chrono::milliseconds time) { timeLimit = time; }

  void setNumThreads(int num) {
    numThreads = std::max(1, std::min(num, maxThreads));
  }

  void clearTT();
  void resetTree();
  MCTSNode *acquireNode(int thread_id);
  void releaseNode(MCTSNode *node);

private:
  void searchThread(MCTSNode *root, Player aiPlayer, std::atomic<bool> &stop,
                    int thread_id);

  int numThreads;
  int maxThreads;
  std::chrono::milliseconds timeLimit;
  double uctK; // UCT 的探索常数

  std::shared_ptr<ConcurrentTT> tt;
  struct NodePool {
    std::vector<MCTSNode *> pool;
    std::mutex mtx;
  };
  std::vector<std::unique_ptr<NodePool>> m_thread_pools;
  std::vector<MCTSNode *> m_all_allocated_nodes;
  std::mutex m_all_nodes_mtx;
  PooledNodePtr m_currentRoot;
  std::pair<int, int> m_aiLastMove;
};