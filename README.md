# 雾港尖塔

一款使用 **C++17 和 Cocos2d-x 4.0** 开发的回合制卡组构筑游戏。从雾港码头出发，在分岔路口选择遭遇，沿途调整牌组、收集遗物，最终挑战断钟尖塔的守卫。

[游戏模式](#游戏模式) · [战斗操作](#战斗操作) · [双人联机](#双人联机) · [Windows 构建](#windows-构建) · [核心测试](#核心测试)

## 游戏模式

在主菜单选择「开始游戏」，然后选择模式。

| 模式 | 玩法 |
| --- | --- |
| 单人冒险 | 选择角色，沿第一章地图前进。生命、牌组和遗物随冒险保留。 |
| 固定种子挑战 | 使用种子 `12345` 开局。可用相同角色、路线和操作复盘战斗，或尝试不同策略。 |
| 双人合作 | 两名玩家在局域网内组队，共同对抗凝胶史莱姆和灰袍祭司。当前为单场战斗，不包含整章地图和战后选牌。 |

### 角色

| 角色 | 生命上限 | 战斗特点 |
| --- | ---: | --- |
| 铁壁战士 | 48 | 每打出一张防御牌，自身额外获得 2 点护盾。新回合最多保留 5 点护盾。 |
| 雾港毒术师 | 40 | 施毒牌对目标额外施加 1 层中毒。可以持续叠毒，也可以用「引爆」消耗中毒造成伤害。 |

### 第一章 · 雾港

```mermaid
flowchart LR
    A[雾港码头] --> B[盐雾矿坑]
    A --> C[古旧钟楼]
    B --> D[潮汐港湾]
    C --> D
    D --> E[灯塔营地]
    E --> F[废弃仓库]
    E --> G[守望哨站 · 精英]
    F --> H[断钟尖塔 · 首领]
    G --> H
```

普通战斗胜利后，可以选一张牌加入牌组，也可以跳过。前往守望哨站需要挑战精英，但获胜选牌后会多一次补给机会。进入断钟尖塔前，记得检查剩余生命和牌组。

## 战斗操作

- **单体攻击**：将手牌拖向敌人，确认指向目标后松开。
- **防御与群体效果**：将不需要指定目标的牌拖到战场中央释放。需要指定友方的牌可拖向自己或队友。
- **取消出牌**：将牌拖回手牌区再松开。
- **查看牌堆**：单机模式下，在自己的回合且动画结束后，点击抽牌堆或弃牌堆查看。
- **结束回合**：先查看敌人头顶的行动意图，再决定如何用完本回合的能量。点击「战斗日志」可查看结算记录。

## 双人联机

两端请使用同一版本。房主负责校验操作并结算战斗，队友提交操作，双方根据房主发来的战斗状态更新界面。

1. 房主选择「开始游戏 → 双人合作 → 进入大厅 → 创建房间」。
2. 队友进入大厅，点击搜索到的房间。若没有搜到，请房主在 Windows 终端运行 `ipconfig`，将当前局域网网卡的 IPv4 地址发给队友。队友填写地址后点击「直接加入」。
3. 双方分别选择角色并点击「准备」。两人都准备好后，由房主点击「开始战斗」。
4. 房主 P1 先行动，结束回合后轮到队友 P2，随后敌人行动。战斗结束后点击「继续」返回模式选择。

**单机双开测试**：启动两个游戏窗口，第一个创建房间，第二个输入 `127.0.0.1` 并直接加入。两台电脑联机时请使用房主的局域网地址，而不是这个回环地址。

| 用途 | 默认端口 | 排查方式 |
| --- | --- | --- |
| 房间发现 | UDP 27941 | 搜不到房间时先尝试直接输入 IP。 |
| 战斗同步 | TCP 27940 | 检查房主是否已建房、两端是否在同一局域网，以及防火墙是否允许该程序在专用网络通信。 |

当前版本断线后需重新建房。端口配置见 [GameConfig.h](Classes/Common/GameConfig.h)。

## Windows 构建

准备 Visual Studio 2022，安装「使用 C++ 的桌面开发」工作负载、Windows SDK 和 CMake 工具。项目要求 CMake 3.16 或更高版本。以下命令使用 Win32 平台。

在 PowerShell 中执行：

```powershell
git clone --branch develop https://github.com/jubilux/CardGame.git
cd CardGame
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32
cmake --build build --config Debug --target CardGame
```

已有仓库时，从项目根目录执行最后两条命令即可。也可以打开生成的 `build/CardGame.sln`，将 **CardGame** 设为启动项目，选择 **Debug / Win32**，按 **Ctrl + F5** 运行。

### 常见构建问题

- **找不到 `GameSession.h`**：如果错误来自 `Classes/Cards/CharacterSelectScene.cpp`，该独立选角场景依赖尚未接入的会话接口。当前菜单由 `HelloWorldScene.cpp` 提供选角流程。可在本地 VS 项目中暂时将前者「从生成中排除」，重新生成 CMake 工程后需检查该设置。
- **找不到 `fog_network.lib`**：在 VS 的「输出 → 生成」中查找最早的编译错误。也可单独执行 `cmake --build build --config Debug --target fog_network`，确认网络库及其依赖能正常生成。
- **中文源码出现代码页警告**：源文件使用 UTF-8。若本地手动建立了 VS 项目，请检查编译选项是否包含 `/utf-8`。

## 核心测试

只验证规则和网络逻辑时，无需启动图形界面。使用独立目录，避免影响游戏工程的构建配置：

```powershell
cmake -S . -B build-tests -DFOGHARBOR_BUILD_GAME=OFF -DBUILD_TESTING=ON
cmake --build build-tests --config Debug
cd build-tests
ctest -C Debug --output-on-failure
```

| 测试 | 覆盖内容 |
| --- | --- |
| [BattleTest](Tests/BattleTest.cpp) | 出牌校验、回合推进和战斗结算 |
| [CardTest](Tests/CardTest.cpp) | 卡牌效果及相关规则 |
| [AdventureTest](Tests/AdventureTest.cpp) | 地图推进、战后奖励和跨模块流程 |
| [NetworkTest](Tests/NetworkTest.cpp) | 消息编解码、房间准备、双端状态一致性及断线处理 |

运行网络测试前请关闭占用上述端口的游戏实例。本机回环测试不能替代两台设备的局域网实测。

## 源码导航

| 目录 | 职责 |
| --- | --- |
| [Classes/Common](Classes/Common) | 公共类型、战斗快照与配置 |
| [Classes/Battle](Classes/Battle) | 战斗规则、回合管理、牌堆、战斗场景和日志 |
| [Classes/Cards](Classes/Cards) | 卡牌、角色、遗物及手牌交互 |
| [Classes/Adventure](Classes/Adventure) | 地图、敌人行为、冒险进度与奖励 |
| [Classes/Network](Classes/Network) | 局域网发现、房间管理、消息传输与战斗同步 |
| [Classes/UI](Classes/UI) | 通用界面组件 |
| [Resources](Resources) | 字体、图像、音效等运行资源 |
