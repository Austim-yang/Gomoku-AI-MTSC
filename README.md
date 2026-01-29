# Gomoku AI (MCTS)

这是一个基于 **蒙特卡洛树搜索 (MCTS)** 算法的五子棋 (Gomoku) AI 项目。项目使用 **C++20** 编写，利用 **Raylib** 进行图形渲染，并集成了 **Dear ImGui** 用于实时调整 AI 参数和游戏控制。

## ✨ 核心特性

* **高性能 AI 引擎**:
* **MCTS (Monte Carlo Tree Search)**: 实现了基于 UCT (Upper Confidence Bound for Trees) 的多线程 MCTS 算法。
* **位棋盘 (Bitboard)**: 使用 `std::bitset` 高效存储棋盘状态，加速落子和胜负判定。
* **启发式评估 (Heuristics)**: 在 MCTS 模拟阶段结合了基于棋型的启发式评分（如活四、冲四、活三等），提高搜索效率。
* **Zobrist 哈希与置换表 (Transposition Table)**: 使用 Zobrist Hashing 记录棋盘状态，通过并发置换表 (Concurrent TT) 减少重复搜索，提升性能。
* **多线程搜索**: 支持配置 AI 思考线程数，充分利用多核 CPU。


* **现代图形界面**:
* **Raylib 渲染**: 流畅的 2D 棋盘绘制，支持高 DPI。
* **交互式相机**: 支持鼠标滚轮缩放和右键拖拽平移棋盘。
* **ImGui 控制面板**: 游戏内实时调整 AI 思考时间、线程数、切换 AI 执黑/执白、开启 AI vs AI 模式等。



## 🛠️ 构建要求

* **编译器**: 支持 **C++20** 的编译器 (如 MSVC, GCC, Clang)。
* **构建工具**: [xmake](https://xmake.io/)。
* **依赖库**:
* `raylib`
* `imgui`
* (所有依赖库均通过 xmake 自动下载和管理)



## 🚀 构建与运行

本项目使用 `xmake` 进行构建，非常简便。

1. **克隆仓库**:
```bash
git clone <repository_url>
cd Gomoku-AI-MTSC

```


2. **编译项目**:
```bash
xmake

```


3. **运行游戏**:
```bash
xmake run

```



## 🎮 操作说明

### 游戏控制

* **落子**: 在轮到玩家回合时，**左键点击** 棋盘交叉点。
* **移动视角**: 按住 **鼠标右键** 并拖动。
* **缩放视角**: 滚动 **鼠标滚轮**。

### 设置面板 (ImGui)

在游戏窗口右侧（或通过 UI 覆盖层）可以看到控制面板：

* **New Game**: 重新开始一局游戏。
* **AI vs. AI Mode**: 开启后 AI 将自动互搏。
* **AI Configuration**:
* `AI Threads`: 设置 AI 搜索使用的线程数量。
* `AI Time (ms)`: 限制 AI 每一步的最大思考时间（毫秒）。
* `AI Plays Black`: 切换 AI 是否执黑先行（新游戏生效）。


## 📂 项目结构

* `src/`: 源代码文件
* `MCTS.cpp`: 蒙特卡洛树搜索的核心逻辑。
* `Bitboard.cpp`: 位棋盘实现及胜负判定。
* `Heuristic.cpp`: 棋型评估函数（五连、活四、活三等）。
* `GameManager.cpp`: 游戏状态管理及 AI 线程调度。
* `Renderer.cpp`: Raylib 绘图逻辑。
* `Zobrist.cpp`: Zobrist 哈希表初始化。


* `include/`: 头文件
* `xmake.lua`: xmake 构建脚本。

## 📝 技术细节

* **位运算优化**: 棋盘大小为 15x15，状态被压缩在 `std::bitset<225>` 中。通过位运算快速检测连珠（水平、垂直、对角线）。
* **增量更新**: 落子时，AI 仅更新受影响区域的启发式分数和哈希值，避免全盘重算。
* **虚拟损失 (Virtual Loss)**: 在多线程 MCTS 中应用虚拟损失机制，防止多个线程探索同一路径，增加搜索的多样性。
