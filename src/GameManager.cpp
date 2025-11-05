#include "GameManager.h"
#include <iostream>
#include <thread>

GameManager::GameManager() {
  m_sharedTT = std::make_shared<ConcurrentTT>(65536);
  int max_threads = std::max(1, (int)std::thread::hardware_concurrency());
  ai_black = std::make_unique<MCTS_AI>(
      std::chrono::milliseconds(settings.aiTimeLimitMs), m_sharedTT,
      max_threads);
  ai_white = std::make_unique<MCTS_AI>(
      std::chrono::milliseconds(settings.aiTimeLimitMs), m_sharedTT,
      max_threads);
  newGame();
}

void GameManager::newGame() {
  if (aiMoveFuture.valid()) {
    try {
      aiMoveFuture.get();
    } catch (const std::exception &e) {
      aiMoveFuture = {};
    }
  }
  if (m_sharedTT) {
    m_sharedTT->clear();
  }
  if (ai_black) {
    ai_black->resetTree();
  }
  if (ai_white) {
    ai_white->resetTree();
  }
  board.reset();
  winner = Player::EMPTY;
  lastMove = {-1, -1};

  if (settings.aiVsAiMode) {
    // AI vs AI 模式
    humanPlayer = Player::EMPTY;          // 没有人类玩家
    aiPlayer = Player::EMPTY;             // （此变量在此模式下未使用）
    currentPlayer = Player::PLAYER_BLACK; // 黑方 AI 先行
    gameState = GameState::AI_THINKING;
    requestAIMove(Player::PLAYER_BLACK, {-1, -1}); // 启动黑方 AI
  } else if (settings.aiPlaysBlack) {              //
    // 玩家 vs AI (AI执黑)
    humanPlayer = Player::PLAYER_WHITE;
    aiPlayer = Player::PLAYER_BLACK;
    currentPlayer = Player::PLAYER_BLACK;
    gameState = GameState::AI_THINKING;
    requestAIMove(Player::PLAYER_BLACK, {-1, -1}); // 启动黑方 AI
  } else {
    // 玩家 vs AI (玩家执黑)
    humanPlayer = Player::PLAYER_BLACK;
    aiPlayer = Player::PLAYER_WHITE;
    currentPlayer = Player::PLAYER_BLACK;
    gameState = GameState::PLAYER_TURN;
  }
}

// 玩家点击
bool GameManager::tryHumanMove(int x, int y) {
  if (gameState != GameState::PLAYER_TURN || settings.aiVsAiMode)
    return false;

  if (board.makeMove(x, y, humanPlayer)) {
    lastMove = {x, y};
    if (board.checkWin(x, y, humanPlayer)) {
      winner = humanPlayer;
      gameState = GameState::GAME_OVER;
    } else if (board.isDraw()) {
      winner = Player::EMPTY;
      gameState = GameState::GAME_OVER;
    } else {
      switchPlayer();
    }
    return true;
  }
  return false;
}

void GameManager::switchPlayer() {
  currentPlayer = (currentPlayer == Player::PLAYER_BLACK)
                      ? Player::PLAYER_WHITE
                      : Player::PLAYER_BLACK;

  if (settings.aiVsAiMode) {
    // AI vs AI 模式: 总是轮到 AI 思考
    gameState = GameState::AI_THINKING;
    requestAIMove(currentPlayer, lastMove); // 启动当前玩家 (黑或白) 的 AI
  } else if (currentPlayer == aiPlayer) {
    // 玩家 vs AI 模式: 轮到 AI 思考
    gameState = GameState::AI_THINKING;
    requestAIMove(aiPlayer, lastMove); // 启动 AI
  } else {
    // 玩家 vs AI 模式: 轮到玩家
    gameState = GameState::PLAYER_TURN;
  }
}

// 异步启动 AI
void GameManager::requestAIMove(Player playerToMove,
                                std::pair<int, int> opponentMove) {
  MCTS_AI *currentAI =
      (playerToMove == Player::PLAYER_BLACK) ? ai_black.get() : ai_white.get();

  aiMoveFuture = std::async(
      std::launch::async, [this, currentAI, playerToMove, opponentMove]() {
        return currentAI->findBestMove(board, playerToMove, opponentMove);
      });
}

// 游戏主循环调用
void GameManager::update() {
  if (gameState == GameState::AI_THINKING) {
    if (aiMoveFuture.valid() && // 确保 future 有效
        aiMoveFuture.wait_for(std::chrono::seconds(0)) ==
            std::future_status::ready) {
      std::pair<int, int> move;
      try {
        move = aiMoveFuture.get();
      } catch (const std::future_error &e) {
        std::cerr << "aiMoveFuture.get() in update() failed (likely benign): "
                  << e.what() << std::endl;
        return;
      }

      if (move.first != -1) {
        board.makeMove(move.first, move.second, currentPlayer);
        lastMove = move;
        if (board.checkWin(move.first, move.second, currentPlayer)) {
          winner = currentPlayer;
          gameState = GameState::GAME_OVER;
        } else if (board.isDraw()) {
          winner = Player::EMPTY;
          gameState = GameState::GAME_OVER;
        } else {
          switchPlayer();
        }
      } else {
        std::cerr << "AI returned invalid move." << std::endl;
        switchPlayer();
      }
    }
  }
}

void GameManager::updateAISettings() {
  if (ai_black) {
    ai_black->setTimeLimit(std::chrono::milliseconds(settings.aiTimeLimitMs));
    ai_black->setNumThreads(settings.aiThreadCount);
  }
  if (ai_white) {
    ai_white->setTimeLimit(std::chrono::milliseconds(settings.aiTimeLimitMs));
    ai_white->setNumThreads(settings.aiThreadCount);
  }
}