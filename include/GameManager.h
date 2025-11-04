#pragma once

#include "Bitboard.h"
#include "MCTS.h"
#include <future>
#include <memory>


// ImGui 设置
struct GameSettings {
  bool showDemoWindow = false;
  bool showMetricsWindow = false;
  int aiThreadCount = 4;
  int aiTimeLimitMs = 2000;  // AI 思考时间 (毫秒)
  bool aiPlaysBlack = false; // AI 是否执黑
  bool aiVsAiMode = false;
};

enum class GameState {
  IDLE,        // 等待开始
  PLAYER_TURN, // 玩家回合
  AI_THINKING, // AI 思考中
  GAME_OVER    // 游戏结束
};

class GameManager {
public:
  GameManager();

  void update(); // 每帧调用
  void newGame();

  // 玩家尝试落子
  bool tryHumanMove(int x, int y);
  void updateAISettings();
  // 获取只读的棋盘引用 (给 Renderer 用)
  const Bitboard &getBoard() const { return board; }
  GameState getState() const { return gameState; }
  Player getWinner() const { return winner; }
  Player getHumanPlayer() const { return humanPlayer; }
  std::pair<int, int> getLastMove() const { return lastMove; }
  GameSettings settings; // ImGui 可以直接修改这个

private:
  void requestAIMove(Player playerToMove, std::pair<int, int> opponentMove);
  void switchPlayer();

  Bitboard board;
  GameState gameState;
  Player currentPlayer;
  Player winner;

  Player humanPlayer;
  Player aiPlayer;

  std::pair<int, int> lastMove;
  std::unique_ptr<MCTS_AI> ai_black;
  std::unique_ptr<MCTS_AI> ai_white;
  std::shared_ptr<ConcurrentTT> m_sharedTT;
  // 异步计算 AI 移动
  std::future<std::pair<int, int>> aiMoveFuture;
};