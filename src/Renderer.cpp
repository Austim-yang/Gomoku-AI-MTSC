#include "Renderer.h"
#include "raylib.h"
#include <imgui.h>
#include <rlImGui.h>
#include <string>


Renderer::Renderer(GameManager &manager) : gameManager(manager) {
  // 初始化棋盘渲染参数
  cellSize = (boardTotalSize - 2 * boardPadding) / (BOARD_SIZE - 1);
  boardOrigin = {boardPadding, boardPadding};
}

void Renderer::update(Camera2D &camera) {
  // (你的模板中已经有了很好的相机控制逻辑)
  // 我们只需要确保它在 Renderer 中被使用
}

std::pair<int, int>
Renderer::getMouseBoardPosition(const Camera2D &camera) const {
  Vector2 mouseWorldPos = GetScreenToWorld2D(GetMousePosition(), camera);

  // 将世界坐标转换为棋盘索引
  // (这需要根据你的相机目标和棋盘原点来精确计算)
  // 假设相机 target(400, 400) 是棋盘中心
  // TODO: 这里的坐标转换需要根据相机和棋盘原点仔细调整

  // 简化的: 假设 (0,0) 是 boardOrigin
  float x_f = (mouseWorldPos.x - boardOrigin.x) / cellSize;
  float y_f = (mouseWorldPos.y - boardOrigin.y) / cellSize;

  // 四舍五入到最近的格子
  int x = static_cast<int>(std::round(x_f));
  int y = static_cast<int>(std::round(y_f));

  if (x >= 0 && x < BOARD_SIZE && y >= 0 && y < BOARD_SIZE) {
    return {x, y};
  }
  return {-1, -1};
}

void Renderer::drawBoard() {
  float boardSize = (BOARD_SIZE - 1) * cellSize;

  // 绘制棋盘线
  for (int i = 0; i < BOARD_SIZE; ++i) {
    // 垂直线
    DrawLineV({boardOrigin.x + i * cellSize, boardOrigin.y},
              {boardOrigin.x + i * cellSize, boardOrigin.y + boardSize},
              DARKGRAY);
    // 水平线
    DrawLineV({boardOrigin.x, boardOrigin.y + i * cellSize},
              {boardOrigin.x + boardSize, boardOrigin.y + i * cellSize},
              DARKGRAY);
  }

  // 绘制天元和星位
  if (BOARD_SIZE == 15) {
    // 定义5个星位的坐标 (索引从0开始)
    const int starPointsCoords[5][2] = {
        {7, 7},  // 天元 (中心点)
        {3, 3},  // 左上星位
        {3, 11}, // 左下星位
        {11, 3}, // 右上星位
        {11, 11} // 右下星位
    };

    // 星位点的半径，让它随棋盘缩放
    float starRadius = cellSize * 0.1f;
    // 确保半径不会太小
    if (starRadius < 3.0f)
      starRadius = 3.0f;

    for (int i = 0; i < 5; ++i) {
      // 将棋盘格坐标转换为屏幕世界坐标
      Vector2 pos = {boardOrigin.x + starPointsCoords[i][0] * cellSize,
                     boardOrigin.y + starPointsCoords[i][1] * cellSize};
      // 绘制一个实心圆
      DrawCircleV(pos, starRadius, DARKGRAY); // 使用和线条一样的颜色
    }
  }
}

void Renderer::drawPieces() {
  float pieceRadius = cellSize * 0.45f;
  const Bitboard &board = gameManager.getBoard();

  for (int y = 0; y < BOARD_SIZE; ++y) {
    for (int x = 0; x < BOARD_SIZE; ++x) {
      Player p = board.getPlayer(x, y);
      if (p != Player::EMPTY) {
        Vector2 pos = {boardOrigin.x + x * cellSize,
                       boardOrigin.y + y * cellSize};
        Color c = (p == Player::PLAYER_BLACK) ? BLACK : WHITE;
        DrawCircleV(pos, pieceRadius, c);
      }
    }
  }
}

void Renderer::drawLastMoveHint() {
  std::pair<int, int> move = gameManager.getLastMove();

  if (move.first == -1 || move.second == -1) {
    return; // 没有棋子可供提示
  }

  Vector2 pos = {boardOrigin.x + move.first * cellSize,
                 boardOrigin.y + move.second * cellSize};

  float pieceRadius = cellSize * 0.45f;
  DrawCircleV(pos, pieceRadius * 0.3f, RED);
}

void Renderer::drawUI() {
  rlImGuiBegin();

  if (gameManager.settings.showDemoWindow) {
    ImGui::ShowDemoWindow(&gameManager.settings.showDemoWindow);
  }
  if (gameManager.settings.showMetricsWindow) {
    ImGui::ShowMetricsWindow(&gameManager.settings.showMetricsWindow);
  }

  // 我们的主设置窗口
  ImGui::Begin("Gomoku AI Settings");

  // 游戏状态
  std::string statusText = "Status: ";
  switch (gameManager.getState()) {
  case GameState::IDLE:
    statusText += "Idle";
    break;
  case GameState::PLAYER_TURN:
    statusText += "Your Turn (Black)";
    if (gameManager.settings.aiPlaysBlack)
      statusText = "Your Turn (White)";
    break;
  case GameState::AI_THINKING:
    statusText += "AI is Thinking...";
    break;
  case GameState::GAME_OVER:
    if (gameManager.getWinner() == Player::EMPTY)
      statusText += "Game Over: DRAW";
    else if (gameManager.settings.aiVsAiMode) {
      // AI vs AI 模式下的特殊提示
      if (gameManager.getWinner() == Player::PLAYER_BLACK)
        statusText += "Game Over: BLACK AI WINS!";
      else
        statusText += "Game Over: WHITE AI WINS!";
    } else if (gameManager.getWinner() == gameManager.getHumanPlayer())
      statusText += "Game Over: YOU WIN!";
    else
      statusText += "Game Over: AI WINS!";
    break;
  }
  ImGui::Text("%s", statusText.c_str());

  if (ImGui::Button("New Game")) {
    gameManager.newGame();
  }

  ImGui::Spacing();
  if (ImGui::Checkbox("AI vs. AI Mode", &gameManager.settings.aiVsAiMode)) {
    gameManager.newGame();
  }
  ImGui::Spacing();

  ImGui::Separator();
  ImGui::Text("AI Configuration");

  bool aiSettingsChanged = false;
  aiSettingsChanged |=
      ImGui::SliderInt("AI Threads", &gameManager.settings.aiThreadCount, 1,
                       std::thread::hardware_concurrency());
  aiSettingsChanged |= ImGui::SliderInt(
      "AI Time (ms)", &gameManager.settings.aiTimeLimitMs, 100, 10000);

  ImGui::BeginDisabled(gameManager.settings.aiVsAiMode);
  aiSettingsChanged |=
      ImGui::Checkbox("AI Plays Black", &gameManager.settings.aiPlaysBlack);
  ImGui::EndDisabled();
  if (aiSettingsChanged && gameManager.getState() != GameState::AI_THINKING) {
    // 实时应用设置
    gameManager.updateAISettings();
    ImGui::Text("Settings applied.");
  } else if (aiSettingsChanged) {
    // 如果 AI 正在思考，则稍后应用
    ImGui::Text("Settings will apply after AI finishes thinking.");
  }

  ImGui::Separator();
  ImGui::Checkbox("Show Demo Window", &gameManager.settings.showDemoWindow);
  ImGui::Checkbox("Show Metrics Window",
                  &gameManager.settings.showMetricsWindow);

  ImGui::End();

  rlImGuiEnd();
}