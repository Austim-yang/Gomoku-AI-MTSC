#include "MCTS.h"
#include "Heuristic.h"
#include <cmath>
#include <iostream>
#include <thread>

constexpr int VIRTUAL_LOSS_VISITS = 3;
constexpr double VIRTUAL_LOSS_WINS = 3.0;
// --- MCTSNode 实现 ---

// 构造函数
MCTSNode::MCTSNode(const Bitboard &board, Player player, ConcurrentTT &tt,
                   MCTSNode *p, std::pair<int, int> m)
    : boardState(board), playerToMove(player), parent(p), move(m), visits(0),
      score(0.0) {

  // 检查是否是终止节点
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
      untriedMoves = boardState.getValidMovesBitset();
      TTEntry *entry = tt.find(boardState.getHash());
      if (entry) {
        visits.store(entry->visits.load(std::memory_order_relaxed),
                     std::memory_order_relaxed);
        score.store(entry->score.load(std::memory_order_relaxed),
                    std::memory_order_relaxed);
      }
    }
  }
}

bool MCTSNode::isTerminal() const { return terminal; }

// 1. 选择 (Selection)
MCTSNode *MCTSNode::selectChild() {

  MCTSNode *bestChild = nullptr;
  double bestScore = -1e9; // 负无穷

  std::lock_guard<std::mutex> lock(mtx);

  // UCT 算法
  // score / visits + C * sqrt(log(parent_visits) / visits)
  for (auto &child : children) {

    double uCVT = 0.0; // 子节点的平均得分 (Win Rate)
    double explorationTerm = 0.0;

    int childVisits = child->visits.load(std::memory_order_relaxed);

    if (child->visits == 0) {
      // 优先选择未访问过的节点
      return child.get();
    } else {
      double childScore = child->score.load(std::memory_order_relaxed);
      uCVT = (child->score / child->visits);

      explorationTerm =
          1.414 * std::sqrt(std::log(static_cast<double>(
                                this->visits.load(std::memory_order_relaxed))) /
                            childVisits);
    }

    double uctScore = (1.0 - uCVT) + explorationTerm;
    
    if (uctScore > bestScore) {
      bestScore = uctScore;
      bestChild = child.get();
    }
  }
  return bestChild;
}

MCTSNode *MCTSNode::selectChild_NoLock() const {
  MCTSNode *bestChild = nullptr;
  double bestScore = -1e9;

  for (auto &child : children) { // <--- 无锁迭代

    double uCVT = 0.0;
    double explorationTerm = 0.0;

    int childVisits = child->visits.load(std::memory_order_relaxed); //

    if (childVisits == 0) {
      return child.get();
    } else {
      double childScore = child->score.load(std::memory_order_relaxed); //
      uCVT = (childScore / childVisits);

      explorationTerm =
          1.414 * std::sqrt(std::log(static_cast<double>(
                                this->visits.load(std::memory_order_relaxed))) /
                            childVisits);
    }

    // (UCT 逻辑: 1.0 - 对手胜率)
    double uctScore = (1.0 - uCVT) + explorationTerm;

    if (uctScore > bestScore) {
      bestScore = uctScore;
      bestChild = child.get();
    }
  }
  return bestChild;
}

// 2. 扩展 (Expansion)
MCTSNode *MCTSNode::expand(ConcurrentTT &tt) {
  std::pair<int, int> nextMove;
  int moveIndex = -1;
  {
    std::lock_guard<std::mutex> lock(mtx);
    if (isFullyExpanded()) {
      return this;
    }
    for (int i = 0; i < BOARD_AREA; ++i) {
      if (untriedMoves.test(i)) {
        moveIndex = i;
        untriedMoves.reset(i); // 标记为已尝试
        break;
      }
    }
    if (moveIndex == -1) {
      return this;
    }

    nextMove = {moveIndex % BOARD_SIZE, moveIndex / BOARD_SIZE};
    ;
  }

  Bitboard nextBoard = boardState.clone();
  nextBoard.makeMove(nextMove.first, nextMove.second, playerToMove);

  Player nextPlayer = (playerToMove == Player::PLAYER_BLACK)
                          ? Player::PLAYER_WHITE
                          : Player::PLAYER_BLACK;

  auto newNode =
      std::make_unique<MCTSNode>(nextBoard, nextPlayer, tt, this, nextMove);
  MCTSNode *newNodePtr = newNode.get();

  {
    std::lock_guard<std::mutex> lock(mtx);
    children.push_back(std::move(newNode));
  }

  return children.back().get();
}

void MCTSNode::expandAllChildren(ConcurrentTT &tt) {
  std::lock_guard<std::mutex> lock(mtx);

  if (isFullyExpanded()) {
    return;
  }

  for (int moveIndex = 0; moveIndex < BOARD_AREA; ++moveIndex) {
    if (untriedMoves.test(moveIndex)) {
      std::pair<int, int> nextMove = {moveIndex % BOARD_SIZE,
                                      moveIndex / BOARD_SIZE};

      Bitboard nextBoard = boardState.clone();
      nextBoard.makeMove(nextMove.first, nextMove.second, playerToMove);

      Player nextPlayer = (playerToMove == Player::PLAYER_BLACK)
                              ? Player::PLAYER_WHITE
                              : Player::PLAYER_BLACK;

      auto newNode =
          std::make_unique<MCTSNode>(nextBoard, nextPlayer, tt, this, nextMove);

      children.push_back(std::move(newNode));
    }
  }
  untriedMoves.reset();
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
  visits.fetch_add(1 - VIRTUAL_LOSS_VISITS, std::memory_order_relaxed);

  double scoreDelta = realResult - VIRTUAL_LOSS_WINS;

  // 使用 compare_exchange_weak 来原子地更新 double
  double oldScore = score.load(std::memory_order_relaxed);
  double newScore = oldScore + scoreDelta;
  while (!score.compare_exchange_weak(oldScore, newScore,
                                      std::memory_order_relaxed,
                                      std::memory_order_relaxed)) {
    newScore = oldScore + scoreDelta;
  }
}

// --- MCTS_AI 实现 ---

MCTS_AI::MCTS_AI(int numThreads, std::chrono::milliseconds timeLimit)
    : numThreads(numThreads), timeLimit(timeLimit), uctK(1.414) {
  if (this->numThreads <= 0)
    this->numThreads = 1;
  tt = std::make_unique<ConcurrentTT>(65536);
}

void MCTS_AI::clearTT() {
  if (tt) {
    tt->clear();
  }
}

// 启动多线程搜索
std::pair<int, int> MCTS_AI::findBestMove(const Bitboard &currentBoard,
                                          Player aiPlayer) {
  std::cout << "AI is thinking..." << std::endl;
  auto startTime = std::chrono::high_resolution_clock::now();

  // 创建根节点
  auto root = std::make_unique<MCTSNode>(currentBoard, aiPlayer, *tt, nullptr,
                                         std::make_pair(-1, -1));

  root->expandAllChildren(*tt);
  std::vector<std::thread> threads;
  std::atomic<bool> stop(false);

  // 启动 N-1 个后台线程 (主线程也算一个)
  for (int i = 0; i < numThreads; ++i) {
    threads.emplace_back(&MCTS_AI::searchThread, this, root.get(), aiPlayer,
                         std::ref(stop));
  }

  // 主线程 (第 N 个线程) 也参与搜索
  // 它会在这里阻塞，直到计时器结束
  std::thread timerThread([&]() {
    std::this_thread::sleep_for(timeLimit);
    stop = true; // 发送停止信号
  });

  searchThread(root.get(), aiPlayer, stop);

  // 等待计时器线程和所有工作线程结束
  timerThread.join();
  for (auto &t : threads) {
    t.join();
  }

  auto endTime = std::chrono::high_resolution_clock::now();
  std::chrono::duration<double> diff = endTime - startTime;
  std::cout << "Thinking finished in " << diff.count() << "s" << std::endl;
  std::cout << "Total simulations: " << root->visits << std::endl;

  // 搜索完成，选择访问次数最多的子节点
  MCTSNode *bestChild = nullptr;
  int maxVisits = -1;

  for (auto &child : root->children) {
    int childVisits = child->visits.load(std::memory_order_relaxed);
    if (child->visits > maxVisits) {
      maxVisits = child->visits;
      bestChild = child.get();
    }
  }

  if (bestChild) {
    return bestChild->move;
  }

  // 如果没有子节点 (不太可能)
  return {-1, -1};
}

// 单个线程的执行体
void MCTS_AI::searchThread(MCTSNode *root, Player aiPlayer,
                           std::atomic<bool> &stop) {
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
        node = node->expand(*tt);
        node->applyVirtualLoss();
        path.push_back(node);
        break;
      } else {
        if (node == root) {
          node = node->selectChild_NoLock();
        } else {
          node = node->selectChild();
        }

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