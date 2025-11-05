#include "Bitboard.h"
#include "Heuristic.h"
#include "Zobrist.h"
#include <bitset>
#include <cassert>


Bitboard::Bitboard() { reset(); }

void Bitboard::reset() {
  boards[0].set();   // 0号位图 (EMPTY) 全部设为 1
  boards[1].reset(); // 1号位图 (BLACK) 全部设为 0
  boards[2].reset(); // 2号位图 (WHITE) 全部设为 0
  moveCount = 0;
  currentHash = 0;
  for (int i = 0; i < BOARD_AREA; ++i) {
    currentHash ^= Zobrist::table[i][(int)Player::EMPTY];
  }
  currentPlayerForHash = Player::PLAYER_BLACK;
  currentHash ^= Zobrist::turnHash[static_cast<int>(currentPlayerForHash)];
  currentHeuristicScore = 0.0;
  validMovesBitset.reset();
  validMovesBitset.set(getIndex(BOARD_SIZE / 2, BOARD_SIZE / 2));
}

bool Bitboard::isValid(int x, int y) const {
  return x >= 0 && x < BOARD_SIZE && y >= 0 && y < BOARD_SIZE;
}

bool Bitboard::isEmpty(int x, int y) const { return boards[0][getIndex(x, y)]; }

Player Bitboard::getPlayer(int x, int y) const {
  if (!isValid(x, y))
    return Player::EMPTY;
  if (boards[1][getIndex(x, y)])
    return Player::PLAYER_BLACK;
  if (boards[2][getIndex(x, y)])
    return Player::PLAYER_WHITE;
  return Player::EMPTY;
}

bool Bitboard::makeMove(int x, int y, Player player) {
  if (!isValid(x, y) || !isEmpty(x, y) || player == Player::EMPTY) {
    return false;
  }

  int index = getIndex(x, y);

  // --- 增量更新开始 ---

  // 1. (增量分数) 获取落子前 4 条线的分数
  double oldScore = getLinesScoreAt(x, y);

  // 2. (Zobrist 哈希) XOR 移除 'EMPTY' 棋子在 (x,y) 处的哈希值
  currentHash ^= Zobrist::table[index][(int)Player::EMPTY];

  // --- 执行落子 ---
  boards[0].reset(index);
  boards[static_cast<int>(player)].set(index);
  moveCount++;
  // --- 落子完毕 ---

  // 3. (增量分数) 获取落子后 4 条线的新分数
  double newScore = getLinesScoreAt(x, y);

  // 4. (增量分数) 更新总分
  // (新分数 - 旧分数) 就是本次落子带来的分数变化
  currentHeuristicScore += (newScore - oldScore);

  // 5. (Zobrist 哈希) XOR 添加 'player' 棋子在 (x,y) 处的哈希值
  currentHash ^= Zobrist::table[index][static_cast<int>(player)];
  currentHash ^= Zobrist::turnHash[static_cast<int>(currentPlayerForHash)];
  currentPlayerForHash = (currentPlayerForHash == Player::PLAYER_BLACK)
                             ? Player::PLAYER_WHITE
                             : Player::PLAYER_BLACK;
  currentHash ^= Zobrist::turnHash[static_cast<int>(currentPlayerForHash)];
  validMovesBitset.reset(index);
  const int radius = getNeighborRadius();
  for (int dy = -radius; dy <= radius; ++dy) {
    for (int dx = -radius; dx <= radius; ++dx) {
      if (dx == 0 && dy == 0)
        continue;

      int nx = x + dx;
      int ny = y + dy;

      if (isValid(nx, ny) && isEmpty(nx, ny)) {
        validMovesBitset.set(getIndex(nx, ny));
      }
    }
  }
  return true;
}

bool Bitboard::isDraw() const { return moveCount == BOARD_AREA; }

bool Bitboard::hasNeighbor(int x, int y) const {
  // 检查周围 8 个方向 (甚至可以扩大到 2 格范围)
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      if (dx == 0 && dy == 0)
        continue;

      int nx = x + dx;
      int ny = y + dy;

      if (isValid(nx, ny) && !isEmpty(nx, ny)) {
        return true; // 找到了一个邻居
      }
    }
  }
  return false;
}

int Bitboard::getNeighborRadius() const {

  if (moveCount < 10)
    return 1;

  return 2;
}

std::vector<std::pair<int, int>> Bitboard::getValidMoves() const {
  std::vector<std::pair<int, int>> moves;
  if (isDraw())
    return moves;

  for (int i = 0; i < BOARD_AREA; ++i) {
    if (validMovesBitset[i]) {
      moves.emplace_back(i % BOARD_SIZE, i / BOARD_SIZE);
    }
  }
  return moves;
}

Bitboard Bitboard::clone() const {
  return *this; // bitset 默认是值拷贝
}

// 胜利检查 (核心算法)
bool Bitboard::checkWin(int lastX, int lastY, Player player) const {
  if (player == Player::EMPTY)
    return false;

  // 四个方向: 水平, 垂直, 左上到右下, 右上到左下
  int DirsX[] = {1, 0, 1, 1};
  int DirsY[] = {0, 1, 1, -1};

  for (int i = 0; i < 4; ++i) {
    int count = 1; // 1 (当前落子)
    // 检查正方向
    count += checkDirection(lastX + DirsX[i], lastY + DirsY[i], DirsX[i],
                            DirsY[i], player);
    // 检查反方向
    count += checkDirection(lastX - DirsX[i], lastY - DirsY[i], -DirsX[i],
                            -DirsY[i], player);

    if (count >= WIN_CONDITION) {
      return true;
    }
  }
  return false;
}

int Bitboard::checkDirection(int x, int y, int dx, int dy,
                             Player player) const {
  int count = 0;
  while (isValid(x, y) && getPlayer(x, y) == player) {
    count++;
    x += dx;
    y += dy;
  }
  return count;
}

double Bitboard::getLinesScoreAt(int x, int y) const {
  if (!isValid(x, y))
    return 0.0;

  double totalLineScore = 0.0;
  uint64_t black_mask, white_mask;

  // 1. 水平线
  black_mask = 0;
  white_mask = 0;
  for (int i = 0; i < BOARD_SIZE; ++i) {
    if (boards[1][getIndex(i, y)]) {
      black_mask |= (1ULL << i);
    } else if (boards[2][getIndex(i, y)]) {
      white_mask |= (1ULL << i);
    }
  }
  totalLineScore +=
      Heuristics::evaluateLine(black_mask, white_mask, BOARD_SIZE);

  // 2. 垂直线
  black_mask = 0;
  white_mask = 0;
  for (int i = 0; i < BOARD_SIZE; ++i) {
    if (boards[1][getIndex(x, i)]) {
      black_mask |= (1ULL << i);
    } else if (boards[2][getIndex(x, i)]) {
      white_mask |= (1ULL << i);
    }
  }
  totalLineScore +=
      Heuristics::evaluateLine(black_mask, white_mask, BOARD_SIZE);

  // 3. 对角线 (左上 -> 右下)
  black_mask = 0;
  white_mask = 0;
  int diagX = x, diagY = y;
  while (diagX > 0 && diagY > 0) {
    diagX--;
    diagY--;
  }
  int line_len = 0;
  while (diagX < BOARD_SIZE && diagY < BOARD_SIZE) {
    if (boards[1][getIndex(diagX, diagY)]) {
      black_mask |= (1ULL << line_len);
    } else if (boards[2][getIndex(diagX, diagY)]) {
      white_mask |= (1ULL << line_len);
    }
    diagX++;
    diagY++;
    line_len++;
  }
  if (line_len >= WIN_CONDITION)
    totalLineScore +=
        Heuristics::evaluateLine(black_mask, white_mask, line_len);

  // 4. 反对角线 (右上 -> 左下)
  black_mask = 0;
  white_mask = 0;
  diagX = x, diagY = y;
  while (diagX < BOARD_SIZE - 1 && diagY > 0) {
    diagX++;
    diagY--;
  }
  line_len = 0;
  while (diagX >= 0 && diagY < BOARD_SIZE) {
    if (boards[1][getIndex(diagX, diagY)]) {
      black_mask |= (1ULL << line_len);
    } else if (boards[2][getIndex(diagX, diagY)]) {
      white_mask |= (1ULL << line_len);
    }
    diagX--;
    diagY++;
    line_len++;
  }
  if (line_len >= WIN_CONDITION)
    totalLineScore +=
        Heuristics::evaluateLine(black_mask, white_mask, line_len);

  return totalLineScore;
}