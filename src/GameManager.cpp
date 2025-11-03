#include "GameManager.h"
#include <iostream>

GameManager::GameManager() {
  ai = std::make_unique<MCTS_AI>(
      settings.aiThreadCount,
      std::chrono::milliseconds(settings.aiTimeLimitMs));
  newGame();
}

void GameManager::newGame() {
  board.reset();
  winner = Player::EMPTY;
  lastMove = {-1, -1};

  if (settings.aiVsAiMode) {
    // AI vs AI 模式
    humanPlayer = Player::EMPTY;          // 没有人类玩家
    aiPlayer = Player::EMPTY;             // （此变量在此模式下未使用）
    currentPlayer = Player::PLAYER_BLACK; // 黑方 AI 先行
    gameState = GameState::AI_THINKING;
    requestAIMove(Player::PLAYER_BLACK); // 启动黑方 AI
  } else if (settings.aiPlaysBlack) {    //
    // 玩家 vs AI (AI执黑)
    humanPlayer = Player::PLAYER_WHITE;
    aiPlayer = Player::PLAYER_BLACK;
    currentPlayer = Player::PLAYER_BLACK;
    gameState = GameState::AI_THINKING;
    requestAIMove(Player::PLAYER_BLACK); // 启动黑方 AI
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
    requestAIMove(currentPlayer); // 启动当前玩家 (黑或白) 的 AI
  } else if (currentPlayer == aiPlayer) {
    // 玩家 vs AI 模式: 轮到 AI 思考
    gameState = GameState::AI_THINKING;
    requestAIMove(aiPlayer); // 启动 AI
  } else {
    // 玩家 vs AI 模式: 轮到玩家
    gameState = GameState::PLAYER_TURN;
  }
}

// 异步启动 AI
void GameManager::requestAIMove(Player playerToMove) {
  if (aiMoveFuture.valid()) {
    try {
      aiMoveFuture.get();
    } catch (const std::exception &e) {
      std::cerr << "aiMoveFuture.get() error during cleanup: " << e.what()
                << std::endl;
    }
  }
  // 更新 AI 的设置 (如果 ImGui 修改了)
  ai = std::make_unique<MCTS_AI>(
      settings.aiThreadCount,
      std::chrono::milliseconds(settings.aiTimeLimitMs));

  // 使用 std::async 启动异步任务
  aiMoveFuture = std::async(std::launch::async, [this, playerToMove]() {
    return ai->findBestMove(board, playerToMove); //
  });
}

// 游戏主循环调用
void GameManager::update() {
  if (gameState == GameState::AI_THINKING) {
    // 检查 AI 是否计算完毕
    // wait_for(0) 会立即返回，不会阻塞
    if (aiMoveFuture.wait_for(std::chrono::seconds(0)) ==
        std::future_status::ready) {
      std::pair<int, int> move = aiMoveFuture.get();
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
        // AI 投降或出错
        std::cerr << "AI returned invalid move." << std::endl;
        switchPlayer();
      }
    }
  }
}