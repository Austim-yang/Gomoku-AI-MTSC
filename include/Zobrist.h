#pragma once

#include "Constants.h" //
#include <cstdint>
#include <vector>

namespace Zobrist {

// Zobrist 表: [位置索引][玩家 (0=EMPTY, 1=BLACK, 2=WHITE)]
extern std::vector<std::vector<uint64_t>> table;

// 初始化 Zobrist 哈希表
void initialize();

} // namespace Zobrist