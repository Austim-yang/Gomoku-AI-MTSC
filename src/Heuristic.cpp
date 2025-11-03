#include "Heuristic.h"
#include <algorithm>
#include <string>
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

struct Pattern {
  std::string pattern;
  double score;
};

const std::vector<Pattern> allPatterns = {
    // 五连 (最高)
    {"OOOOO", Heuristics::SCORE_FIVE},

    // 活四
    {"EOOOOE", Heuristics::SCORE_LIVE_FOUR},

    // 冲四 / 死四
    {"XOOOOE", SCORE_DEAD_FOUR},
    {"EOOOOX", SCORE_DEAD_FOUR},
    {"OOEOO", SCORE_DEAD_FOUR},
    {"OEOOO", SCORE_DEAD_FOUR},
    {"OOOEO", SCORE_DEAD_FOUR},

    // 活三
    {"EOOOE", Heuristics::SCORE_LIVE_THREE},  // E OO E (中间空) -> _ O O _ O _
    {"EOOEOE", Heuristics::SCORE_LIVE_THREE}, // E OO EO E
    {"EOEOOE", Heuristics::SCORE_LIVE_THREE}, // E O EO O E

    // 眠三
    {"XOOOE", SCORE_DEAD_THREE},
    {"EOOOX", SCORE_DEAD_THREE},
    {"XOEOOE", SCORE_DEAD_THREE},
    {"EOEOOX", SCORE_DEAD_THREE},
    {"XOOEOE", SCORE_DEAD_THREE},
    {"EOOEOX", SCORE_DEAD_THREE},
    {"XOOOEX", SCORE_DEAD_THREE}, // 两边被堵的活三 (技术上也算眠三)
    {"OOEEO", SCORE_DEAD_THREE},  // O O _ _ O
    {"OEEOO", SCORE_DEAD_THREE},  // O _ _ O O
    {"OEOEO", SCORE_DEAD_THREE},  // O _ O _ O

    // 活二
    {"EOOE", SCORE_LIVE_TWO},   // E OO E
    {"EOEOE", SCORE_LIVE_TWO},  // E O _ O E
    {"EEOOE", SCORE_LIVE_TWO},  // EE OO E
    {"EOOEE", SCORE_LIVE_TWO},  // E OO EE
    {"EOEEOE", SCORE_LIVE_TWO}, // E O _ _ O E

    // 眠二
    {"XOOE", SCORE_DEAD_TWO},
    {"EOOX", SCORE_DEAD_TWO},
    {"XOEOE", SCORE_DEAD_TWO},
    {"EOEOX", SCORE_DEAD_TWO},
    {"XOEEOE", SCORE_DEAD_TWO},
    {"EOEEOX", SCORE_DEAD_TWO},
    {"OEEEO", SCORE_DEAD_TWO}, // O _ _ _ O

    // 活一 (意义不大，但可以有)
    {"EEEEE", 0.0}, // 避免空行
    // { "EOE", SCORE_LIVE_ONE },

    // 眠一
    {"XOE", SCORE_DEAD_ONE}
    // { "EOX", SCORE_DEAD_ONE }
};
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

  std::string line_str;
  line_str.reserve(line.size());
  for (Player p : line) {
    if (p == Player::PLAYER_BLACK)
      line_str += 'B';
    else if (p == Player::PLAYER_WHITE)
      line_str += 'W';
    else
      line_str += 'E';
  }
  {
    std::string my_line_str = line_str;
    // O = 我方, X = 对方
    std::replace(my_line_str.begin(), my_line_str.end(),
                 (perspectivePlayer == Player::PLAYER_BLACK ? 'B' : 'W'), 'O');
    std::replace(my_line_str.begin(), my_line_str.end(),
                 (opponentPlayer == Player::PLAYER_BLACK ? 'B' : 'W'), 'X');

    // 遍历所有模式
    for (const auto &pat : allPatterns) {
      size_t pos = my_line_str.find(pat.pattern);
      while (pos != std::string::npos) {
        myScore += pat.score;
        // 消耗掉这个模式，避免重复计数 (例如 OOOOO 包含 OO)
        for (size_t i = 0; i < pat.pattern.length(); ++i) {
          if (pos + i < my_line_str.length()) {
            my_line_str[pos + i] = 'Z'; // 'Z' = 已消耗
          }
        }
        pos = my_line_str.find(pat.pattern, pos);
      }
    }
  }

  {
    std::string opp_line_str = line_str;
    // O = 对方, X = 我方
    std::replace(opp_line_str.begin(), opp_line_str.end(),
                 (opponentPlayer == Player::PLAYER_BLACK ? 'B' : 'W'), 'O');
    std::replace(opp_line_str.begin(), opp_line_str.end(),
                 (perspectivePlayer == Player::PLAYER_BLACK ? 'B' : 'W'), 'X');

    // 遍历所有模式
    for (const auto &pat : allPatterns) {
      size_t pos = opp_line_str.find(pat.pattern);
      while (pos != std::string::npos) {
        oppScore += pat.score;
        // 消耗
        for (size_t i = 0; i < pat.pattern.length(); ++i) {
          if (pos + i < opp_line_str.length()) {
            opp_line_str[pos + i] = 'Z';
          }
        }
        pos = opp_line_str.find(pat.pattern, pos);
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