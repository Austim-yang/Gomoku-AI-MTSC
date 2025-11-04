#include "Zobrist.h"
#include "Constants.h"
#include <random>


namespace Zobrist {

// 定义表
std::vector<std::vector<uint64_t>> table;
std::vector<uint64_t> turnHash;

void initialize() {
  std::mt19937_64 gen(0); // 使用固定的种子 (0) 来保证每次运行哈希值都一样
  std::uniform_int_distribution<uint64_t> dis;

  int numPlayers = 3; // 0=EMPTY, 1=BLACK, 2=WHITE
  int boardArea = BOARD_SIZE * BOARD_SIZE;

  table.resize(boardArea);
  for (int i = 0; i < boardArea; ++i) {
    table[i].resize(numPlayers);
    for (int j = 0; j < numPlayers; ++j) {
      table[i][j] = dis(gen);
    }
  }
  turnHash.resize(numPlayers);
  for (int i = 0; i < numPlayers; ++i) {
    turnHash[i] = dis(gen);
  }
}

} // namespace Zobrist