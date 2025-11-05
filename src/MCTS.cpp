#include "MCTS.h"
#include "Heuristic.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
#include <thread>

constexpr int VIRTUAL_LOSS_VISITS = 3;
constexpr double VIRTUAL_LOSS_WINS = 3.0;
constexpr int MCTS_MAX_BRANCHING_FACTOR = 20;

NodePoolDeleter::NodePoolDeleter(MCTS_AI *owner) : ai_owner(owner) {}
void NodePoolDeleter::operator()(MCTSNode *node) const {
  if (ai_owner) {
    ai_owner->releaseNode(node);
  }
}
// --- MCTSNode 实现 ---

bool MCTSNode::isFullyExpanded() const {
  std::lock_guard<std::mutex> lock(expandMtx);
  return untriedMoveIndices.empty();
}

// 构造函数
MCTSNode::MCTSNode()
    : playerToMove(Player::EMPTY), parent(nullptr), move({-1, -1}), visits(0),
      score(0.0), terminal(false), ai_owner(nullptr), thread_id(0) {}

void MCTSNode::reset(const Bitboard &board, Player player, ConcurrentTT &tt,
                     MCTSNode *p, std::pair<int, int> m, MCTS_AI *owner,
                     int id) {
  boardState = board;
  playerToMove = player;
  parent = p;
  move = m;
  visits.store(0, std::memory_order_relaxed);
  score.store(0.0, std::memory_order_relaxed);
  exploitationScore.store(0.0, std::memory_order_relaxed);
  ai_owner = owner;
  thread_id = id;

  children.clear();
  untriedMoveIndices.clear();

  if (move.first != -1) {
    Player lastPlayer = (player == Player::PLAYER_BLACK) ? Player::PLAYER_WHITE
                                                         : Player::PLAYER_BLACK;
    terminal = boardState.checkWin(move.first, move.second, lastPlayer);
  } else {
    terminal = false;
  }

  if (!terminal) {
    terminal = boardState.isDraw();
    if (!terminal) {
      const auto &validMoves = boardState.getValidMovesBitset();
      untriedMoveIndices.reserve(validMoves.count());
      for (int i = 0; i < BOARD_AREA; ++i) {
        if (validMoves.test(i)) {
          untriedMoveIndices.push_back(i);
        }
      }
      std::random_device rd;
      std::mt19937 g(rd());
      std::shuffle(untriedMoveIndices.begin(), untriedMoveIndices.end(), g);

      // 从 TT 加载分数
      TTEntry *entry = tt.find(boardState.getHash());
      if (entry) {
        int v = entry->visits.load(std::memory_order_relaxed);
        double s = entry->score.load(std::memory_order_relaxed);
        visits.store(entry->visits.load(std::memory_order_relaxed),
                     std::memory_order_relaxed);
        score.store(entry->score.load(std::memory_order_relaxed),
                    std::memory_order_relaxed);
        if (v > 0) {
          exploitationScore.store(1.0 - (s / v),
                                  std::memory_order_relaxed); // <--- 初始化
        }
      }
    }
  }
}

bool MCTSNode::isTerminal() const { return terminal; }

// 1. 选择 (Selection)
MCTSNode *MCTSNode::selectChild() {
  std::shared_lock<std::shared_mutex> lock(childrenMtx);
  MCTSNode *bestChild = nullptr;
  double bestScore = -1e9;
  double logParentVisits = std::log(
      static_cast<double>(this->visits.load(std::memory_order_relaxed)));
  for (auto &child : children) {

    int childVisits = child->visits.load(std::memory_order_relaxed);
    double childScore = child->score.load(std::memory_order_relaxed);

    if (childVisits == 0) {
      return child.get();
    }
    double exploitation =
        child->exploitationScore.load(std::memory_order_relaxed);
    double explorationTerm = 1.414 * std::sqrt(logParentVisits / childVisits);

    double uctScore = exploitation + explorationTerm;

    if (uctScore > bestScore) {
      bestScore = uctScore;
      bestChild = child.get();
    }
  }
  return bestChild;
}

// 2. 扩展 (Expansion)
MCTSNode *MCTSNode::expand(ConcurrentTT &tt, int thread_id) {
  std::pair<int, int> nextMove;
  int moveIndex = -1;
  {
    std::lock_guard<std::mutex> lock(expandMtx); // 锁定 untriedMoveIndices
    if (untriedMoveIndices.empty()) {
      return this; // 没有可扩展的了
    }
    moveIndex = untriedMoveIndices.back();
    untriedMoveIndices.pop_back();
  }

  nextMove = {moveIndex % BOARD_SIZE, moveIndex / BOARD_SIZE};
  Bitboard nextBoard = boardState.clone();
  nextBoard.makeMove(nextMove.first, nextMove.second, playerToMove);

  Player nextPlayer = (playerToMove == Player::PLAYER_BLACK)
                          ? Player::PLAYER_WHITE
                          : Player::PLAYER_BLACK;

  MCTSNode *newNodePtr = ai_owner->acquireNode(thread_id);
  newNodePtr->reset(nextBoard, nextPlayer, tt, this, nextMove, ai_owner,
                    thread_id);

  {
    std::unique_lock<std::shared_mutex> lock(childrenMtx);
    children.push_back(PooledNodePtr(newNodePtr, NodePoolDeleter(ai_owner)));
  }

  return newNodePtr;
}

void MCTSNode::expandAllChildren(ConcurrentTT &tt, int thread_id) {
  std::lock_guard<std::mutex> expandLock(expandMtx);
  std::unique_lock<std::shared_mutex> childrenLock(childrenMtx);

  if (untriedMoveIndices.empty()) {
    return;
  }

  for (int moveIndex : untriedMoveIndices) {
    std::pair<int, int> nextMove = {moveIndex % BOARD_SIZE,
                                    moveIndex / BOARD_SIZE};

    Bitboard nextBoard = boardState.clone();
    nextBoard.makeMove(nextMove.first, nextMove.second, playerToMove);

    Player nextPlayer = (playerToMove == Player::PLAYER_BLACK)
                            ? Player::PLAYER_WHITE
                            : Player::PLAYER_BLACK;

    MCTSNode *newNodePtr = ai_owner->acquireNode(thread_id);
    newNodePtr->reset(nextBoard, nextPlayer, tt, this, nextMove, ai_owner,
                      thread_id);

    children.push_back(PooledNodePtr(newNodePtr, NodePoolDeleter(ai_owner)));
  }
  untriedMoveIndices.clear();
}

// 3. 模拟 (Simulation / Rollout)
double MCTSNode::simulate() {
  if (this->terminal) {
    Player lastPlayer = (playerToMove == Player::PLAYER_BLACK)
                            ? Player::PLAYER_WHITE
                            : Player::PLAYER_BLACK;

    if (boardState.checkWin(move.first, move.second, lastPlayer)) {
      return 0.0; // 对手赢了
    } else {
      return 0.5; // 是平局
    }
  }

  double absoluteScore = this->boardState.getHeuristicScore();
  double rawScore = (this->playerToMove == Player::PLAYER_BLACK)
                        ? absoluteScore
                        : (absoluteScore * -1.0);

  // 3. 归一化分数
  if (std::isinf(rawScore)) {
    return (rawScore > 0) ? 1.0 : 0.0;
  }

  double scaledScore = std::tanh(rawScore / Heuristics::SCORE_LIVE_THREE);
  double normalizedScore = (scaledScore + 1.0) * 0.5;

  return normalizedScore;
}

void MCTSNode::applyVirtualLoss() {
  visits.fetch_add(VIRTUAL_LOSS_VISITS, std::memory_order_relaxed);
  score.fetch_add(VIRTUAL_LOSS_WINS, std::memory_order_relaxed);
}

void MCTSNode::revertVirtualLoss(double realResult) {
  int v_before =
      visits.fetch_add(1 - VIRTUAL_LOSS_VISITS, std::memory_order_relaxed);
  int v_after = v_before + 1 - VIRTUAL_LOSS_VISITS;

  double scoreDelta = realResult - VIRTUAL_LOSS_WINS;
  double s_before = score.load(std::memory_order_relaxed);
  double s_after = s_before + scoreDelta;
  while (!score.compare_exchange_weak(s_before, s_after,
                                      std::memory_order_relaxed,
                                      std::memory_order_relaxed)) {
    s_after = s_before + scoreDelta;
  }
  if (v_after > 0) {
    exploitationScore.store(1.0 - (s_after / v_after),
                            std::memory_order_relaxed);
  } else {
    exploitationScore.store(0.0, std::memory_order_relaxed);
  }
}

MCTSNode *MCTSNode::findChildByMove(std::pair<int, int> move) {
  std::shared_lock<std::shared_mutex> lock(childrenMtx); // 读锁
  for (const auto &child : children) {
    if (child->move == move) {
      return child.get();
    }
  }
  return nullptr;
}

PooledNodePtr MCTSNode::detachChild(MCTSNode *childToDetach) {
  std::unique_lock<std::shared_mutex> lock(childrenMtx); // 写锁
  for (auto it = children.begin(); it != children.end(); ++it) {
    if (it->get() == childToDetach) {
      PooledNodePtr detachedNode = std::move(*it);
      children.erase(it);
      return detachedNode;
    }
  }
  return nullptr;
}

// --- MCTS_AI 实现 ---
MCTS_AI::MCTS_AI(std::chrono::milliseconds timeLimit,
                 std::shared_ptr<ConcurrentTT> sharedTT, int maxThreads)
    : numThreads(maxThreads), maxThreads(maxThreads), timeLimit(timeLimit),
      uctK(1.414), m_aiLastMove({-1, -1}), tt(sharedTT) {
  if (this->numThreads <= 0)
    this->numThreads = 1;
  m_thread_pools.reserve(maxThreads);
  for (int i = 0; i < maxThreads; ++i) {
    m_thread_pools.push_back(std::make_unique<NodePool>());
  }
}

MCTS_AI::~MCTS_AI() {
  m_currentRoot.reset();
  std::lock_guard<std::mutex> lock(m_all_nodes_mtx);
  for (auto *node : m_all_allocated_nodes) {
    delete node;
  }
  m_all_allocated_nodes.clear();
}

MCTSNode *MCTS_AI::acquireNode(int thread_id) {
  std::lock_guard<std::mutex> lock(m_thread_pools[thread_id]->mtx);
  auto &pool = m_thread_pools[thread_id]->pool;
  if (!pool.empty()) {
    MCTSNode *node = pool.back();
    pool.pop_back();
    return node;
  }
  MCTSNode *newNode = new MCTSNode();
  std::lock_guard<std::mutex> all_nodes_lock(m_all_nodes_mtx);
  m_all_allocated_nodes.push_back(newNode);
  return newNode;
}

void MCTS_AI::releaseNode(MCTSNode *node) {
  if (!node)
    return;
  node->children.clear();
  int origin_thread_id = node->thread_id;
  std::lock_guard<std::mutex> lock(m_thread_pools[origin_thread_id]->mtx);
  m_thread_pools[origin_thread_id]->pool.push_back(node);
}

void MCTS_AI::clearTT() {
  if (tt) {
    tt->clear();
  }
}

void MCTS_AI::resetTree() {
  m_currentRoot.reset();
  m_aiLastMove = {-1, -1};
}

// 启动多线程搜索
std::pair<int, int>
MCTS_AI::findBestMove(const Bitboard &currentBoard, Player aiPlayer,
                      std::pair<int, int> opponentLastMove) {
  std::cout << "AI is thinking..." << std::endl;
  auto startTime = std::chrono::high_resolution_clock::now();
  bool treeReused = false;
  if (m_currentRoot) {
    MCTSNode *aiMoveNode = m_currentRoot->findChildByMove(m_aiLastMove);

    if (aiMoveNode) {
      MCTSNode *opponentMoveNode =
          aiMoveNode->findChildByMove(opponentLastMove);

      if (opponentMoveNode) {
        PooledNodePtr newRoot = aiMoveNode->detachChild(opponentMoveNode);
        m_currentRoot = std::move(newRoot);
        m_currentRoot->parent = nullptr;
        std::cout << "Tree reused. Root visits: " << m_currentRoot->visits
                  << std::endl;
        treeReused = true;
      } else {
        std::cout << "Opponent move not in tree. Discarding tree." << std::endl;
        m_currentRoot.reset();
      }
    } else {
      std::cout << "AI move not in tree. Discarding tree." << std::endl;
      m_currentRoot.reset();
    }
  }
  if (!m_currentRoot) {
    std::cout << "Creating new tree root." << std::endl;
    int root_thread_id = 0;
    MCTSNode *rootNode = acquireNode(root_thread_id);
    rootNode->reset(currentBoard, aiPlayer, *tt, nullptr, {-1, -1}, this,
                    root_thread_id);
    m_currentRoot = PooledNodePtr(rootNode, NodePoolDeleter(this));
  }

  std::vector<std::thread> threads;
  std::atomic<bool> stop(false);

  // 启动 N-1 个后台线程 (主线程也算一个)
  for (int i = 0; i < numThreads - 1; ++i) {
    threads.emplace_back(&MCTS_AI::searchThread, this, m_currentRoot.get(),
                         aiPlayer, std::ref(stop), i + 1);
  }

  std::thread timerThread([&]() {
    std::this_thread::sleep_for(timeLimit);
    stop = true; // 发送停止信号
  });

  searchThread(m_currentRoot.get(), aiPlayer, stop, 0);

  // 等待计时器线程和所有工作线程结束
  timerThread.join();
  for (auto &t : threads) {
    t.join();
  }

  auto endTime = std::chrono::high_resolution_clock::now();
  std::chrono::duration<double> diff = endTime - startTime;
  std::cout << "Thinking finished in " << diff.count() << "s" << std::endl;
  std::cout << "Total simulations: " << m_currentRoot->visits << std::endl;

  // 搜索完成，选择访问次数最多的子节点
  MCTSNode *bestChild = nullptr;
  int maxVisits = -1;

  std::shared_lock<std::shared_mutex> lock(m_currentRoot->childrenMtx);
  for (auto &child : m_currentRoot->children) {
    int childVisits = child->visits.load(std::memory_order_relaxed);
    if (childVisits > maxVisits) {
      maxVisits = childVisits;
      bestChild = child.get();
    }
  }

  if (bestChild) {
    m_aiLastMove = bestChild->move;
    return bestChild->move;
  }

  m_aiLastMove = {-1, -1};
  return {-1, -1};
}

// 单个线程的执行体
void MCTS_AI::searchThread(MCTSNode *root, Player aiPlayer,
                           std::atomic<bool> &stop, int thread_id) {
  while (!stop) {
    std::vector<MCTSNode *> path;
    MCTSNode *node = root;
    MCTSNode *lastValidNode = root;
    while (true) {
      lastValidNode = node;
      node->applyVirtualLoss();
      path.push_back(node);

      if (node->isTerminal()) {
        break;
      }

      if (!node->isFullyExpanded()) {
        node = node->expand(*tt, thread_id);
        node->applyVirtualLoss();
        path.push_back(node);
        break;
      } else {

        node = node->selectChild();

        if (node == nullptr) {
          node = lastValidNode;
          break;
        }
      }
    }

    double result = node->simulate();

    for (auto it = path.rbegin(); it != path.rend(); ++it) {
      MCTSNode *node_in_path = *it;

      node_in_path->revertVirtualLoss(result);

      int final_visits = node_in_path->visits.load(std::memory_order_relaxed);
      double final_score = node_in_path->score.load(std::memory_order_relaxed);

      if (final_visits > 0) {
        uint64_t hash = node_in_path->boardState.getHash();
        this->tt->update(hash, final_visits, final_score);
      }

      result = 1.0 - result;
    }
  }
}