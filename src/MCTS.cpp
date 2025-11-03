#include "MCTS.h"
#include "Heuristic.h"
#include <cmath>
#include <iostream>
#include <random>
#include <thread>

// --- MCTSNode 实现 ---

// 构造函数
MCTSNode::MCTSNode(const Bitboard &board, Player player, MCTSNode *p,
                   std::pair<int, int> m)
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
      untriedMoves = boardState.getValidMoves();
      // 随机打乱未尝试的移动 (可选, 但有好处)
      std::shuffle(untriedMoves.begin(), untriedMoves.end(),
                   std::mt19937(std::random_device()()));
    }
  }
}

bool MCTSNode::isFullyExpanded() const { return untriedMoves.empty(); }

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
MCTSNode *MCTSNode::expand() {
  std::pair<int, int> nextMove;
  {
    std::lock_guard<std::mutex> lock(mtx);
    if (isFullyExpanded()) {
      return this;
    }
    nextMove = untriedMoves.back();
    untriedMoves.pop_back();
  }

  Bitboard nextBoard = boardState.clone();
  nextBoard.makeMove(nextMove.first, nextMove.second, playerToMove);

  Player nextPlayer = (playerToMove == Player::PLAYER_BLACK)
                          ? Player::PLAYER_WHITE
                          : Player::PLAYER_BLACK;

  auto newNode =
      std::make_unique<MCTSNode>(nextBoard, nextPlayer, this, nextMove);
  MCTSNode *newNodePtr = newNode.get();

  {
    std::lock_guard<std::mutex> lock(mtx);
    children.push_back(std::move(newNode));
  }

  return children.back().get();
}

void MCTSNode::expandAllChildren() {
  std::lock_guard<std::mutex> lock(mtx);

  while (!isFullyExpanded()) {

    std::pair<int, int> nextMove = untriedMoves.back();
    untriedMoves.pop_back();

    Bitboard nextBoard = boardState.clone();
    nextBoard.makeMove(nextMove.first, nextMove.second, playerToMove);

    Player nextPlayer = (playerToMove == Player::PLAYER_BLACK)
                            ? Player::PLAYER_WHITE
                            : Player::PLAYER_BLACK;

    auto newNode =
        std::make_unique<MCTSNode>(nextBoard, nextPlayer, this, nextMove);

    children.push_back(std::move(newNode));
  }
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

// 4. 反向传播 (Backpropagation)
void MCTSNode::backpropagate(double result) {
  MCTSNode *node = this;
  while (node != nullptr) {
    node->visits.fetch_add(1, std::memory_order_relaxed);

    double oldScore = node->score.load(std::memory_order_relaxed);
    double newScore = oldScore + result;

    while (!node->score.compare_exchange_weak(oldScore, newScore,
                                              std::memory_order_relaxed,
                                              std::memory_order_relaxed)) {
      // 如果失败 (意味着另一个线程修改了它)，
      // 重新计算 newScore 并重试
      newScore = oldScore + result;
    }
    // 切换 result，因为父节点是另一方玩家
    result = 1.0 - result;

    node = node->parent;
  }
}

// --- MCTS_AI 实现 ---

MCTS_AI::MCTS_AI(int numThreads, std::chrono::milliseconds timeLimit)
    : numThreads(numThreads), timeLimit(timeLimit), uctK(1.414) {
  if (this->numThreads <= 0)
    this->numThreads = 1;
}

// 启动多线程搜索
std::pair<int, int> MCTS_AI::findBestMove(const Bitboard &currentBoard,
                                          Player aiPlayer) {
  std::cout << "AI is thinking..." << std::endl;
  auto startTime = std::chrono::high_resolution_clock::now();

  // 创建根节点
  auto root = std::make_unique<MCTSNode>(currentBoard, aiPlayer, nullptr,
                                         std::make_pair(-1, -1));

  root->expandAllChildren();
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
    // 1. 选择
    MCTSNode *node = root->selectChild_NoLock();
    if (node == nullptr) {
      continue;
    }
    MCTSNode *lastValidNode = root;
    while (!node->isTerminal()) {
      lastValidNode = node;
      if (!node->isFullyExpanded()) {
        node = node->expand();
        break;
      } else {
        node = node->selectChild();
      }

      if (node == nullptr) {
        node = lastValidNode;
        break;
      }
    }

    
    double result = node->simulate();

    node->backpropagate(result);
  }
}