#include "Heuristic.h"
#include <algorithm>
#include <vector>

// --- 启发式分数定义 ---
const double Heuristics::SCORE_FIVE = 100000000.0;
const double Heuristics::SCORE_LIVE_FOUR = 10000000.0;
const double Heuristics::SCORE_LIVE_THREE = 200000.0;

namespace {

const int OWN = 1;
const int OPP = 2;
const int EMPTY = 0;

struct BitwisePattern {
  uint64_t player_mask; // 'O' (我方) 掩码
  uint64_t all_mask;    // 'O' 和 'X' (我方和敌方) 掩码
  int length;
  double score;
};

constexpr BitwisePattern P(const char *s, double score) {
  BitwisePattern p = {0, 0, 0, score};
  int len = 0;
  for (const char *c = s; *c; ++c, ++len) {
    if (len >= 64)
      break;
    if (*c == 'O') {
      p.player_mask |= (1ULL << len);
      p.all_mask |= (1ULL << len);
    } else if (*c == 'X') {
      p.all_mask |= (1ULL << len);
    }
  }
  p.length = len;
  return p;
}

const std::vector<BitwisePattern> &getInternalPatterns() {
  const double SCORE_DEAD_FOUR = 500000.0;
  const double SCORE_DEAD_THREE = 5000.0;
  const double SCORE_LIVE_TWO = 1000.0;
  const double SCORE_DEAD_TWO = 100.0;
  const double SCORE_DEAD_ONE = 1.0;

  static const std::vector<BitwisePattern> internalPatterns = {
      // 五连
      P("OOOOO", Heuristics::SCORE_FIVE),
      // 活四
      P("EOOOOE", Heuristics::SCORE_LIVE_FOUR), 
      // 冲四 / 死四
      P("XOOOOE", SCORE_DEAD_FOUR), 
      P("EOOOOX", SCORE_DEAD_FOUR), 
      P("OOEOO", SCORE_DEAD_FOUR),  
      P("OEOOO", SCORE_DEAD_FOUR),  
      P("OOOEO", SCORE_DEAD_FOUR),  
      // 活三
      P("EOOOE", Heuristics::SCORE_LIVE_THREE),  
      P("EOOEOE", Heuristics::SCORE_LIVE_THREE), 
      P("EOEOOE", Heuristics::SCORE_LIVE_THREE), 
      // 眠三
      P("XOOOE", SCORE_DEAD_THREE),  
      P("EOOOX", SCORE_DEAD_THREE),  
      P("XOEOOE", SCORE_DEAD_THREE), 
      P("EOEOOX", SCORE_DEAD_THREE), 
      P("XOOEOE", SCORE_DEAD_THREE), 
      P("EOOEOX", SCORE_DEAD_THREE), 
      P("XOOOEX", SCORE_DEAD_THREE), 
      P("OOEEO", SCORE_DEAD_THREE),  
      P("OEEOO", SCORE_DEAD_THREE),  
      P("OEOEO", SCORE_DEAD_THREE),  
      // 活二
      P("EOOE", SCORE_LIVE_TWO),   
      P("EOEOE", SCORE_LIVE_TWO),  
      P("EEOOE", SCORE_LIVE_TWO),  
      P("EOOEE", SCORE_LIVE_TWO),  
      P("EOEEOE", SCORE_LIVE_TWO), 
      // 眠二
      P("XOOE", SCORE_DEAD_TWO),   
      P("EOOX", SCORE_DEAD_TWO),   
      P("XOEOE", SCORE_DEAD_TWO),
      P("EOEOX", SCORE_DEAD_TWO),
      P("XOEEOE", SCORE_DEAD_TWO),
      P("EOEEOX", SCORE_DEAD_TWO),
      P("OEEEO", SCORE_DEAD_TWO),
      // 眠一
      P("XOE", SCORE_DEAD_ONE)
  };
  return internalPatterns;
}

double calculateScoreForLineBitwise(uint64_t player_line,
                                    uint64_t opponent_line, int line_length) {
  if (line_length < WIN_CONDITION)
    return 0.0;

  uint64_t all_line = player_line | opponent_line;
  uint64_t used_mask = 0; // 用于消耗棋子
  double totalScore = 0.0;

  static const auto &internalPatterns = getInternalPatterns();

  for (const auto &pat : internalPatterns) {
    if (pat.length > line_length)
      continue;

    uint64_t length_mask = (1ULL << pat.length) - 1;
    uint64_t empty_mask = (~pat.all_mask) & length_mask;

    for (int i = 0; i <= line_length - pat.length; ++i) {

      bool all_pieces_match =
          (((all_line >> i) & pat.all_mask) == pat.all_mask);

      if (!all_pieces_match)
        continue;

      bool empty_match = (((all_line >> i) & empty_mask) == 0);

      if (!empty_match)
        continue;

      bool player_match =
          (((player_line >> i) & pat.player_mask) == pat.player_mask);

      if (!player_match)
        continue;

      bool used_match = ((used_mask >> i) & pat.player_mask) != 0;

      if (!used_match) {
        totalScore += pat.score;
        used_mask |= (pat.player_mask << i);
      }
    }
  }
  return totalScore;
}
} // namespace

// --- 公共接口的实现 ---

double Heuristics::evaluateLine(uint64_t player_line, uint64_t opponent_line,
                                int line_length) {
  double myScore =
      calculateScoreForLineBitwise(player_line, opponent_line, line_length);

  double oppScore =
      calculateScoreForLineBitwise(opponent_line, player_line, line_length);

  return myScore - oppScore;
}

namespace {
void getLineMasks(const Bitboard &board, int x, int y, int dx, int dy, int len,
                  Player perspectivePlayer, uint64_t &player_mask,
                  uint64_t &opponent_mask) {
  player_mask = 0;
  opponent_mask = 0;
  Player oppPlayer = (perspectivePlayer == Player::PLAYER_BLACK)
                         ? Player::PLAYER_WHITE
                         : Player::PLAYER_BLACK;

  for (int i = 0; i < len; ++i) {
    Player p = board.getPlayer(x, y);
    if (p == perspectivePlayer) {
      player_mask |= (1ULL << i);
    } else if (p == oppPlayer) {
      opponent_mask |= (1ULL << i);
    }
    x += dx;
    y += dy;
  }
}
} // namespace

double Heuristics::evaluateBoard(const Bitboard &board,
                                 Player perspectivePlayer) {
  double totalScore = 0.0;
  uint64_t player_mask, opponent_mask;

  // 1. 评估所有水平线
  for (int y = 0; y < BOARD_SIZE; ++y) {
    getLineMasks(board, 0, y, 1, 0, BOARD_SIZE, perspectivePlayer, player_mask,
                 opponent_mask);
    totalScore += evaluateLine(player_mask, opponent_mask, BOARD_SIZE);
  }

  // 2. 评估所有垂直线
  for (int x = 0; x < BOARD_SIZE; ++x) {
    getLineMasks(board, x, 0, 0, 1, BOARD_SIZE, perspectivePlayer, player_mask,
                 opponent_mask);
    totalScore += evaluateLine(player_mask, opponent_mask, BOARD_SIZE);
  }

  // 3. 评估所有对角线 (左上到右下)
  // 主对角线及上半部分
  for (int k = 0; k < BOARD_SIZE; ++k) {
    int x = k, y = 0;
    int len = std::min(BOARD_SIZE - k, BOARD_SIZE - y);
    if (len >= WIN_CONDITION) {
      getLineMasks(board, x, y, 1, 1, len, perspectivePlayer, player_mask,
                   opponent_mask);
      totalScore += evaluateLine(player_mask, opponent_mask, len);
    }
  }
  // 主对角线以下部分 (不含主对角线)
  for (int k = 1; k < BOARD_SIZE; ++k) {
    int x = 0, y = k;
    int len = std::min(BOARD_SIZE - x, BOARD_SIZE - k);
    if (len >= WIN_CONDITION) {
      getLineMasks(board, x, y, 1, 1, len, perspectivePlayer, player_mask,
                   opponent_mask);
      totalScore += evaluateLine(player_mask, opponent_mask, len);
    }
  }

  // 4. 评估所有对角线 (右上到左下)
  // 主反向对角线及上半部分
  for (int k = 0; k < BOARD_SIZE; ++k) {
    int x = k, y = 0;
    int len = std::min(k + 1, BOARD_SIZE - y);
    if (len >= WIN_CONDITION) {
      getLineMasks(board, x, y, -1, 1, len, perspectivePlayer, player_mask,
                   opponent_mask);
      totalScore += evaluateLine(player_mask, opponent_mask, len);
    }
  }
  // 主反向对角线以下部分
  for (int k = 1; k < BOARD_SIZE; ++k) {
    int x = BOARD_SIZE - 1, y = k;
    int len = std::min(x + 1, BOARD_SIZE - k);
    if (len >= WIN_CONDITION) {
      getLineMasks(board, x, y, -1, 1, len, perspectivePlayer, player_mask,
                   opponent_mask);
      totalScore += evaluateLine(player_mask, opponent_mask, len);
    }
  }

  return totalScore;
}