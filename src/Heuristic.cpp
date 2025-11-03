#include "Heuristic.h"
#include <map>
#include <vector>

// --- 启发式分数定义 ---
// 这些分数是经过精心设计的，用于五子棋评估
const double Heuristics::SCORE_FIVE = 100000000.0;
const double Heuristics::SCORE_LIVE_FOUR = 10000000.0;
const double SCORE_DEAD_FOUR = 500000.0; // 冲四 / 死四
const double Heuristics::SCORE_LIVE_THREE = 200000.0;
const double SCORE_DEAD_THREE = 5000.0;  // 眠三 / 死三
const double SCORE_LIVE_TWO = 1000.0;    // 活二
const double SCORE_DEAD_TWO = 100.0;     // 眠二 / 死二
const double SCORE_LIVE_ONE = 10.0;      // 活一
const double SCORE_DEAD_ONE = 1.0;       // 眠一

// --- 公共接口的实现 ---

/**
 * @brief 评估一条线上的所有棋型
 * @param line 要分析的棋子数组 (Player::EMPTY, PLAYER_BLACK, PLAYER_WHITE)
 * @param perspectivePlayer 我们的 AI 玩家
 * @return 这条线的分数 (我方分数 - 对方分数)
 */
double Heuristics::evaluateLine(const std::vector<Player> &line, Player perspectivePlayer) {
  Player opponentPlayer = (perspectivePlayer == Player::PLAYER_BLACK)
                              ? Player::PLAYER_WHITE
                              : Player::PLAYER_BLACK;

  double myScore = 0.0;
  double oppScore = 0.0;

  // 使用一个 map 来存储每种棋型的分数
  // 键: 棋型 (4: 活四, -4: 死四, 3: 活三, -3: 死三, etc.)
  std::map<int, double> scoreMap;
  scoreMap[5] = Heuristics::SCORE_FIVE;
  scoreMap[4] = Heuristics::SCORE_LIVE_FOUR;
  scoreMap[-4] = SCORE_DEAD_FOUR;
  scoreMap[3] = Heuristics::SCORE_LIVE_THREE;
  scoreMap[-3] = SCORE_DEAD_THREE;
  scoreMap[2] = SCORE_LIVE_TWO;
  scoreMap[-2] = SCORE_DEAD_TWO;
  scoreMap[1] = SCORE_LIVE_ONE;
  scoreMap[-1] = SCORE_DEAD_ONE;

  // 遍历这条线上的每个玩家
  for (Player player : {perspectivePlayer, opponentPlayer}) {
    double &currentScore = (player == perspectivePlayer) ? myScore : oppScore;

    // 遍历线的每个可能的起始位置
    for (int i = 0; i < line.size(); ++i) {
      if (line[i] != player)
        continue;

      // 1. 检查五连 (OOOOO)
      if (i + 4 < line.size() && line[i + 1] == player &&
          line[i + 2] == player && line[i + 3] == player &&
          line[i + 4] == player) {
        currentScore += scoreMap[5];
      }

      // 2. 检查活四 (_OOOO_)
      if (i > 0 && i + 4 < line.size() && line[i - 1] == Player::EMPTY &&
          line[i + 1] == player && line[i + 2] == player &&
          line[i + 3] == player && line[i + 4] == Player::EMPTY) {
        currentScore += scoreMap[4];
      }

      // 3. 检查冲四 (XOOOO_ 或 _OOOOX 或 OO_OO)
      // XOOOO_
      if (i > 0 && i + 4 < line.size() && line[i - 1] != Player::EMPTY &&
          line[i - 1] != player && // 对手的棋子
          line[i + 1] == player && line[i + 2] == player &&
          line[i + 3] == player && line[i + 4] == Player::EMPTY) {
        currentScore += scoreMap[-4];
      }
      // _OOOOX
      if (i > 0 && i + 4 < line.size() && line[i - 1] == Player::EMPTY &&
          line[i + 1] == player && line[i + 2] == player &&
          line[i + 3] == player && line[i + 4] != Player::EMPTY &&
          line[i + 4] != player) { // 对手的棋子
        currentScore += scoreMap[-4];
      }
      // OO_OO
      if (i + 4 < line.size() && line[i + 1] == player &&
          line[i + 2] == Player::EMPTY && line[i + 3] == player &&
          line[i + 4] == player) {
        currentScore += scoreMap[-4];
      }
      // O_OOO
      if (i + 4 < line.size() && line[i + 1] == Player::EMPTY &&
          line[i + 2] == player && line[i + 3] == player &&
          line[i + 4] == player) {
        currentScore += scoreMap[-4];
      }
      // OOO_O
      if (i + 4 < line.size() && line[i + 1] == player &&
          line[i + 2] == player && line[i + 3] == Player::EMPTY &&
          line[i + 4] == player) {
        currentScore += scoreMap[-4];
      }

      // 4. 检查活三 (_OOO_)
      if (i > 0 && i + 3 < line.size() && line[i - 1] == Player::EMPTY &&
          line[i + 1] == player && line[i + 2] == player &&
          line[i + 3] == Player::EMPTY) {
        currentScore += scoreMap[3];
      }
      // _O_OO_
      if (i > 0 && i + 4 < line.size() && line[i - 1] == Player::EMPTY &&
          line[i + 1] == Player::EMPTY && line[i + 2] == player &&
          line[i + 3] == player && line[i + 4] == Player::EMPTY) {
        currentScore += scoreMap[3];
      }
      // _OO_O_
      if (i > 0 && i + 4 < line.size() && line[i - 1] == Player::EMPTY &&
          line[i + 1] == player && line[i + 2] == Player::EMPTY &&
          line[i + 3] == player && line[i + 4] == Player::EMPTY) {
        currentScore += scoreMap[3];
      }

      // 5. 检查眠三 (XOOO_ 或 _OOOX 或 _O_OOX 或 XOO_O_)
      // XOOO_
      if (i > 0 && i + 3 < line.size() && line[i - 1] != Player::EMPTY &&
          line[i - 1] != player && // 对手
          line[i + 1] == player && line[i + 2] == player &&
          line[i + 3] == Player::EMPTY) {
        currentScore += scoreMap[-3];
      }
      // _OOOX
      if (i > 0 && i + 3 < line.size() && line[i - 1] == Player::EMPTY &&
          line[i + 1] == player && line[i + 2] == player &&
          line[i + 3] != Player::EMPTY && line[i + 3] != player) { // 对手
        currentScore += scoreMap[-3];
      }
      // (还有很多眠三组合，这里只列举最常见的几种)
      // O_O_O (被两边堵住)
      if (i > 0 && i + 4 < line.size() && line[i - 1] != player &&
          line[i + 1] == Player::EMPTY && line[i + 2] == player &&
          line[i + 3] == Player::EMPTY && line[i + 4] == player) {
        currentScore += scoreMap[-3];
      }

      // 6. 检查活二 (_OO_)
      if (i > 0 && i + 2 < line.size() && line[i - 1] == Player::EMPTY &&
          line[i + 1] == player && line[i + 2] == Player::EMPTY) {
        currentScore += scoreMap[2];
      }
      // _O_O_
      if (i > 0 && i + 3 < line.size() && line[i - 1] == Player::EMPTY &&
          line[i + 1] == Player::EMPTY && line[i + 2] == player &&
          line[i + 3] == Player::EMPTY) {
        currentScore += scoreMap[2];
      }

      // 7. 检查眠二 (XOO_ 或 _OOX)
      // XOO_
      if (i > 0 && i + 2 < line.size() && line[i - 1] != Player::EMPTY &&
          line[i - 1] != player && // 对手
          line[i + 1] == player && line[i + 2] == Player::EMPTY) {
        currentScore += scoreMap[-2];
      }
      // _OOX
      if (i > 0 && i + 2 < line.size() && line[i - 1] == Player::EMPTY &&
          line[i + 1] == player && line[i + 2] != Player::EMPTY &&
          line[i + 2] != player) { // 对手
        currentScore += scoreMap[-2];
      }
    }
  }

  return myScore - oppScore;
}

double Heuristics::evaluateBoard(const Bitboard &board,
                                 Player perspectivePlayer) {
  double totalScore = 0.0;
  std::vector<Player> line(BOARD_SIZE);

  // 1. 评估所有水平线
  for (int y = 0; y < BOARD_SIZE; ++y) {
    for (int x = 0; x < BOARD_SIZE; ++x) {
      line[x] = board.getPlayer(x, y);
    }
    totalScore += evaluateLine(line, perspectivePlayer);
  }

  // 2. 评估所有垂直线
  for (int x = 0; x < BOARD_SIZE; ++x) {
    for (int y = 0; y < BOARD_SIZE; ++y) {
      line[y] = board.getPlayer(x, y);
    }
    totalScore += evaluateLine(line, perspectivePlayer);
  }

  // 3. 评估所有对角线 (左上到右下)
  // 主对角线及上半部分
  for (int k = 0; k < BOARD_SIZE; ++k) {
    line.clear();
    for (int y = 0, x = k; y < BOARD_SIZE && x < BOARD_SIZE; ++y, ++x) {
      if (x < 0)
        continue;
      line.push_back(board.getPlayer(x, y));
    }
    totalScore += evaluateLine(line, perspectivePlayer);
  }
  // 主对角线以下部分 (不含主对角线)
  for (int k = 1; k < BOARD_SIZE; ++k) {
    line.clear();
    for (int x = 0, y = k; y < BOARD_SIZE && x < BOARD_SIZE; ++x, ++y) {
      if (y < 0)
        continue;
      line.push_back(board.getPlayer(x, y));
    }
    totalScore += evaluateLine(line, perspectivePlayer);
  }

  // 4. 评估所有对角线 (右上到左下)
  // 主反向对角线及上半部分
  for (int k = 0; k < BOARD_SIZE; ++k) {
    line.clear();
    for (int y = 0, x = k; y < BOARD_SIZE && x >= 0; ++y, --x) {
      if (x >= BOARD_SIZE)
        continue;
      line.push_back(board.getPlayer(x, y));
    }
    totalScore += evaluateLine(line, perspectivePlayer);
  }
  // 主反向对角线以下部分
  for (int k = 1; k < BOARD_SIZE; ++k) {
    line.clear();
    for (int y = k, x = BOARD_SIZE - 1; y < BOARD_SIZE && x >= 0; ++y, --x) {
      if (y >= BOARD_SIZE)
        continue;
      line.push_back(board.getPlayer(x, y));
    }
    totalScore += evaluateLine(line, perspectivePlayer);
  }

  return totalScore;
}