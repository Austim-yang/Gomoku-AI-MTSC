#include "Heuristic.h"
#include <string>
#include <vector>

// --- 启发式分数定义 ---
// 这些分数是经过精心设计的，用于五子棋评估
const double Heuristics::SCORE_FIVE = 100000000.0;
const double Heuristics::SCORE_LIVE_FOUR = 10000000.0;
const double Heuristics::SCORE_LIVE_THREE = 200000.0;

namespace {

const int OWN = 1;
const int OPP = 2;
const int EMPTY = 0;

struct InternalPattern {
  std::vector<int> pattern;
  double score;
};

const std::vector<InternalPattern> &getInternalPatterns() {
  // 这些分数定义现在是此函数的局部常量
  const double SCORE_DEAD_FOUR = 500000.0;
  const double SCORE_DEAD_THREE = 5000.0;
  const double SCORE_LIVE_TWO = 1000.0;
  const double SCORE_DEAD_TWO = 100.0;
  const double SCORE_DEAD_ONE = 1.0;

  // 辅助函数，将 "OEX" 字符串转换为 {OWN, EMPTY, OPP}
  auto P = [](const std::string &s) -> std::vector<int> {
    std::vector<int> v;
    v.reserve(s.length());
    for (char c : s) {
      if (c == 'O')
        v.push_back(OWN);
      else if (c == 'X')
        v.push_back(OPP);
      else if (c == 'E')
        v.push_back(EMPTY);
    }
    return v;
  };

  static const std::vector<InternalPattern> internalPatterns = {
      // 五连
      {P("OOOOO"), Heuristics::SCORE_FIVE},
      // 活四
      {P("EOOOOE"), Heuristics::SCORE_LIVE_FOUR},
      // 冲四 / 死四
      {P("XOOOOE"), SCORE_DEAD_FOUR},
      {P("EOOOOX"), SCORE_DEAD_FOUR},
      {P("OOEOO"), SCORE_DEAD_FOUR},
      {P("OEOOO"), SCORE_DEAD_FOUR},
      {P("OOOEO"), SCORE_DEAD_FOUR},
      // 活三
      {P("EOOOE"), Heuristics::SCORE_LIVE_THREE},
      {P("EOOEOE"), Heuristics::SCORE_LIVE_THREE},
      {P("EOEOOE"), Heuristics::SCORE_LIVE_THREE},
      // 眠三
      {P("XOOOE"), SCORE_DEAD_THREE},
      {P("EOOOX"), SCORE_DEAD_THREE},
      {P("XOEOOE"), SCORE_DEAD_THREE},
      {P("EOEOOX"), SCORE_DEAD_THREE},
      {P("XOOEOE"), SCORE_DEAD_THREE},
      {P("EOOEOX"), SCORE_DEAD_THREE},
      {P("XOOOEX"), SCORE_DEAD_THREE},
      {P("OOEEO"), SCORE_DEAD_THREE},
      {P("OEEOO"), SCORE_DEAD_THREE},
      {P("OEOEO"), SCORE_DEAD_THREE},
      // 活二
      {P("EOOE"), SCORE_LIVE_TWO},
      {P("EOEOE"), SCORE_LIVE_TWO},
      {P("EEOOE"), SCORE_LIVE_TWO},
      {P("EOOEE"), SCORE_LIVE_TWO},
      {P("EOEEOE"), SCORE_LIVE_TWO},
      // 眠二
      {P("XOOE"), SCORE_DEAD_TWO},
      {P("EOOX"), SCORE_DEAD_TWO},
      {P("XOEOE"), SCORE_DEAD_TWO},
      {P("EOEOX"), SCORE_DEAD_TWO},
      {P("XOEEOE"), SCORE_DEAD_TWO},
      {P("EOEEOX"), SCORE_DEAD_TWO},
      {P("OEEEO"), SCORE_DEAD_TWO},
      // 眠一
      {P("XOE"), SCORE_DEAD_ONE}};
  return internalPatterns;
}

/**
 * @brief 核心辅助函数：计算单条线对单个玩家的分数
 * @param line 棋盘线
 * @param perspectivePlayer 我们要计算分数的玩家
 * @return 这条线的分数
 */
double calculateScoreForLine(const std::vector<Player> &line,
                             Player perspectivePlayer) {
  if (line.empty())
    return 0.0;

  int n = line.size();
  // 1. 创建映射后的 line 和 'used' 数组 (在栈上，非常快)
  int mappedLine[BOARD_SIZE];
  bool used[BOARD_SIZE] = {false};
  double totalScore = 0.0;

  Player opponentPlayer = (perspectivePlayer == Player::PLAYER_BLACK)
                              ? Player::PLAYER_WHITE
                              : Player::PLAYER_BLACK;

  // 2. 将 Player 映射到 0, 1, 2
  for (int i = 0; i < n; ++i) {
    if (line[i] == perspectivePlayer)
      mappedLine[i] = OWN;
    else if (line[i] == opponentPlayer)
      mappedLine[i] = OPP;
    else
      mappedLine[i] = EMPTY;
  }

  static const auto &internalPatterns = getInternalPatterns();

  // 3. 按优先级（分数）从高到低遍历所有模式
  for (const auto &pat : internalPatterns) {
    int patLen = pat.pattern.size();
    if (patLen > n)
      continue;

    // 4. 在 line 上滑动模式窗口
    for (int i = 0; i <= n - patLen; ++i) {
      bool match = true;

      // 5. 检查是否匹配
      for (int k = 0; k < patLen; ++k) {
        if (mappedLine[i + k] != pat.pattern[k]) {
          match = false;
          break;
        }
        // 关键：检查 'O' (OWN) 棋子是否已被更高优先级的模式用过
        if (mappedLine[i + k] == OWN && used[i + k]) {
          match = false;
          break;
        }
      }

      if (match) {
        totalScore += pat.score;
        // 6. 消耗棋子：将所有 'O' (OWN) 标记为已使用
        for (int k = 0; k < patLen; ++k) {
          if (pat.pattern[k] == OWN) {
            used[i + k] = true;
          }
        }
      }
    }
  }
  return totalScore;
}
} // namespace

// --- 公共接口的实现 ---

/**
 * @brief 评估一条线上的所有棋型
 * @param line 要分析的棋子数组 (Player::EMPTY, PLAYER_BLACK, PLAYER_WHITE)
 * @param perspectivePlayer 我们的 AI 玩家
 * @return 这条线的分数 (我方分数 - 对方分数)
 */
double Heuristics::evaluateLine(const std::vector<Player> &line,
                                Player perspectivePlayer) {
  double myScore = calculateScoreForLine(line, perspectivePlayer);

  // 2. 计算对方分数
  Player opponentPlayer = (perspectivePlayer == Player::PLAYER_BLACK)
                              ? Player::PLAYER_WHITE
                              : Player::PLAYER_BLACK;
  double oppScore = calculateScoreForLine(line, opponentPlayer);

  // 3. 返回净分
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
    if (line.size() >= WIN_CONDITION) // 优化：太短的线不评估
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