#pragma once

#include "GameManager.h"
#include <raylib.h>

class Renderer {
public:
  // 接收 GameManager 的引用，以便读取数据
  Renderer(GameManager &manager);

  void update(Camera2D &camera); // 处理缩放、平移等
  void drawBoard();
  void drawPieces();
  void drawUI(); // ImGui 窗口
  void drawLastMoveHint();
  // 将屏幕坐标转换为棋盘格子坐标
  std::pair<int, int> getMouseBoardPosition(const Camera2D &camera) const;

private:
  GameManager &gameManager; // 只读引用

  // 棋盘渲染参数
  float boardPadding = 40.0f;
  float boardTotalSize = 800.0f;
  float cellSize;
  Vector2 boardOrigin;
};