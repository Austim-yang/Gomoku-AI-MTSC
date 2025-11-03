#include <imgui.h>
#include <raylib.h>
#include <rlImGui.h>

#include "GameManager.h"
#include "Renderer.h"
#include "Zobrist.h"

float ScaleToDPIF(float value) { return GetWindowScaleDPI().x * value; }
int ScaleToDPII(int value) { return int(GetWindowScaleDPI().x * value); }

int main(int, char **) {
  SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
  InitWindow(1280, 900, "GOMOKU MCTS AI");
  SetTargetFPS(144);
  rlImGuiSetup(true);
  Zobrist::initialize();

  ImGuiIO &io = ImGui::GetIO();
  (void)io;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
  if (!IsWindowState(FLAG_WINDOW_HIGHDPI)) {
    io.DisplayFramebufferScale.x = GetWindowScaleDPI().x;
    io.DisplayFramebufferScale.y = GetWindowScaleDPI().y;
  }

  static constexpr int DefaultFonSize = 20;
  ImFontConfig defaultConfig;
  defaultConfig.SizePixels = DefaultFonSize;

  if (!IsWindowState(FLAG_WINDOW_HIGHDPI)) {
    defaultConfig.SizePixels = defaultConfig.SizePixels * GetWindowScaleDPI().y;
    defaultConfig.RasterizerMultiply = GetWindowScaleDPI().y;
  }

  defaultConfig.PixelSnapH = true;
  io.Fonts->AddFontDefault(&defaultConfig);
  const char *fontPath = "c:\\Windows\\Fonts\\segoeui.ttf";
  io.Fonts->Clear();
  io.Fonts->AddFontFromFileTTF(fontPath, DefaultFonSize);

  bool show_demo_window = false;

  GameManager gameManager;
  Renderer renderer(gameManager);

  Camera2D camera = {};
  camera.offset = Vector2{GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f};
  camera.target = Vector2{400.0f, 400.0f};
  camera.rotation = 0.0f;
  camera.zoom = 1.0f;

  while (!WindowShouldClose()) {
    if (IsWindowResized()) {
      camera.offset =
          Vector2{GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f};
    }
    if (!io.WantCaptureMouse) {
      if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
        Vector2 delta = GetMouseDelta();
        camera.target.x -= delta.x / camera.zoom;
        camera.target.y -= delta.y / camera.zoom;
      }
      float wheel = GetMouseWheelMove();
      if (wheel != 0) {
        Vector2 mouseWorldPos = GetScreenToWorld2D(GetMousePosition(), camera);
        camera.offset = GetMousePosition();
        camera.target = mouseWorldPos;

        camera.zoom += wheel * 0.25f;
        if (camera.zoom < 0.1f)
          camera.zoom = 0.1f;
        if (camera.zoom > 500.0f)
          camera.zoom = 500.0f;
      }
    }

    if (!io.WantCaptureMouse && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (gameManager.getState() == GameState::PLAYER_TURN) {
        std::pair<int, int> pos = renderer.getMouseBoardPosition(camera);
        if (pos.first != -1) {
          gameManager.tryHumanMove(pos.first, pos.second);
        }
      }
    }

    gameManager.update();

    BeginDrawing();
    ClearBackground(BEIGE);
    BeginMode2D(camera);
    renderer.drawBoard(); 
    renderer.drawPieces();
    renderer.drawLastMoveHint();
    EndMode2D();
    DrawFPS(10, 10);

    renderer.drawUI();
    // rlImGuiBegin();

    // if (show_demo_window)
    //   ImGui::ShowDemoWindow(&show_demo_window);

    // {
    //   ImGui::Begin("Menu");
      
    //   ImGui::End();
    // }

    // rlImGuiEnd();
    EndDrawing();
  }
  rlImGuiShutdown();
  CloseWindow();
  return 0;
}