# 雾港尖塔

一款使用 **C++ 和 Cocos2d-x 4.0** 开发的回合制卡组构筑游戏。玩家在雾港选择冒险路线，沿途调整牌组、收集遗物和药剂，最终挑战断钟守卫。

![雾港尖塔主菜单](docs/screenshots/main-menu.webp)

[快速开始](#快速开始) · [游戏模式](#游戏模式) · [战斗操作](#战斗操作) · [双人联机](#双人联机) · [Windows 构建](#windows-构建) · [Android 手机移植](#android-手机移植) · [核心测试](#核心测试) · [项目结构](#项目结构) · [源码导航](#源码导航) · [课程知识点与 AI 使用说明](#课程知识点与-ai-使用说明)

## 快速开始

| 手头已有的文件 | 启动方式 |
| --- | --- |
| Windows 运行包 | 完整解压后双击 `CardGame.exe`，保留同目录的 DLL 和 `Resources` 文件夹。 |
| Android 安装包 | 将 `CardGame.apk` 保存到支持 ARM64 的 Android 7.0 及以上手机，点击安装，横屏游玩。 |
| 项目源码 | 电脑端参见 [Windows 构建](#windows-构建)，手机端参见 [手动生成 APK](#手动生成-apk)。 |

初次游玩建议选择「单人冒险」和试玩难度。进入地图后点击青绿色路线连接的节点。进入战斗后，先看敌人头顶的行动意图，再决定保留多少能量用于防御。

## 游戏模式

在主菜单选择「开始游戏」，即可进入模式选择界面。

![模式选择：单人冒险、双人合作和固定种子挑战](docs/screenshots/game-modes.webp)

| 模式 | 玩法 |
| --- | --- |
| 单人冒险 | 选择角色，沿第一章地图前进。生命、牌组、药剂和遗物随冒险保留。 |
| 固定种子挑战 | 使用种子 `12345` 开局。可用相同角色、路线和操作复盘战斗，或尝试不同策略。 |
| 双人合作 | 两名玩家在局域网内组队，共同对抗凝胶史莱姆和灰袍祭司。当前为单场战斗，不包含整章地图和战后选牌。 |

### 角色

| 角色 | 生命上限 | 战斗特点 |
| --- | ---: | --- |
| 铁壁战士 | 47 | 每打出一张防御牌，自身额外获得 1 点护盾。新回合最多保留 2 点护盾。 |
| 雾港毒术师 | 46 | 施毒牌对目标额外施加 1 层中毒。可以持续叠毒，也可以用「引爆」消耗中毒造成伤害。 |

### 第一章 · 雾港

地图上，金色标记表示当前位置，青绿色连线指向可前往的节点。随机地图的路线随种子变化，途中可能遇到奇遇、普通战斗或精英战斗。

![第一章雾港地图：码头、分支路线、营地与断钟尖塔](docs/screenshots/chapter-map.webp)

战斗胜利后可选一张牌加入牌组，也可以跳过。营地可恢复生命或领取遗物。挑战精英获胜后还有药剂补给。

## 战斗操作

![铁壁战士对战灰袍祭司，敌方意图为攻击 4 点并施加 2 层中毒](docs/screenshots/battle.webp)

敌人头顶显示下一步行动和目标。图中战士的 4 点护盾可以抵消本轮攻击，但无法阻止中毒。中毒在角色回合开始时直接扣除生命，随后减少 1 层。

- **单体攻击**：将手牌拖向敌人，确认指向目标后松开。
- **防御与群体效果**：将不需要指定目标的牌拖到战场中央释放。需要指定友方的牌可拖向自己或队友。
- **取消出牌**：将牌拖回手牌区再松开。
- **查看牌堆**：单机模式下，在自己的回合且动画结束后，点击抽牌堆或弃牌堆查看。
- **使用药剂**：单人模式下，点击顶部药瓶选择使用或丢弃。剧毒药剂需要指定敌人，在 Windows 上按 Esc 或点击右键可取消瞄准。
- **结束回合**：先查看敌人头顶的行动意图，再决定如何用完本回合的能量。点击「战斗日志」可查看结算记录。

### 回合与效果结算

1. **回合开始**：首轮保留开场遗物提供的护盾。自第二轮起，先按角色的保留上限处理剩余护盾，再结算中毒。存活的玩家恢复至 3 点能量，默认抽 5 张牌。
2. **出牌检查**：系统检查当前行动玩家、手牌归属、能量和目标。操作无效时会提示原因，不扣能量，也不移除手牌。
3. **效果顺序**：先执行卡牌效果，再将牌放入弃牌堆。若出牌者仍存活，先触发角色被动，再按遗物列表顺序触发对应效果。随后刷新敌人意图并检查胜负。
4. **回合结束**：先结算回合结束时触发的遗物，再将剩余手牌放入弃牌堆。合作战斗会跳过阵亡玩家，所有存活玩家行动完毕后轮到敌方。
5. **抽牌与洗牌**：需要抽牌而抽牌堆为空时，系统将弃牌堆洗回抽牌堆。两堆都空时停止抽牌。查看抽牌堆时只对展示副本排序，不改变实际抽牌顺序。

例如，角色有 4 点护盾，受到 6 点直接伤害后，护盾归零，生命减少 2 点。若角色还带有 3 层中毒，且在下回合开始前没有其他状态变化，中毒会直接扣除 3 点生命，剩余 2 层。

### 药剂

单人冒险有 3 个药剂槽。战斗中点击已持有的药瓶，可以选择「使用」或「丢弃」。丢弃不会触发药效。

| 药剂 | 目标 | 使用效果 |
| --- | --- | --- |
| 钢铁药剂 | 自己 | 获得 12 点护盾 |
| 剧毒药剂 | 指定敌人 | 施加 5 层中毒 |
| 能量药剂 | 自己 | 获得 2 点能量 |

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

**两台设备如何检查同步**：双方进入战斗后，确认当前行动玩家和敌人生命值一致。若手中有「援护」，将它拖向队友，两端应显示相同的护盾变化。结束回合后，再检查行动权是否切换。两名玩家各自持有手牌和能量，不必相同。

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

### 打包 Windows 运行版

在项目根目录运行以下命令，生成 Release 版本并定位可执行文件：

```powershell
cmake --build build --config Release --target CardGame
Get-ChildItem .\build -Recurse -Filter CardGame.exe |
    Where-Object { $_.Directory.Name -eq 'Release' } |
    Select-Object -ExpandProperty FullName
```

构建完成后，[CMakeLists.txt](CMakeLists.txt) 会将运行依赖和 `Resources` 复制到程序输出目录。把该目录中的 `CardGame.exe`、全部运行时 DLL 和完整的 `Resources` 一起压缩。不要只复制 EXE，也不要混用 Debug 和 Release 的 DLL。

将压缩包解压到项目之外的新目录，双击程序，检查主菜单、中文字体、战斗背景和音效，再完成一场战斗并返回菜单。这样可以发现依赖开发目录才能运行的问题。

### 常见构建问题

- **找不到 `fog_network.lib`**：在 VS 的「输出 → 生成」中查找最早的编译错误。也可单独执行 `cmake --build build --config Debug --target fog_network`，确认网络库及其依赖能正常生成。
- **中文源码出现代码页警告**：源文件使用 UTF-8。若本地手动建立了 VS 项目，请检查编译选项是否包含 `/utf-8`。

## Android 手机移植

当前 [Android APK 工作流](.github/workflows/android.yml) 生成供测试与演示使用的 **ARM64 Debug APK**，不是应用商店发布包。手机系统需为 Android 7.0（API 24）或以上，并支持 `arm64-v8a`。仅支持 32 位应用的系统和 x86 模拟器不适用。

### 下载与安装

1. 已经拿到 `CardGame.apk` 的玩家可直接跳至第 3 步。自行下载时，登录有仓库访问权限的 GitHub 账号，打开 [Android APK 构建记录](https://github.com/jubilux/CardGame/actions/workflows/android.yml)。
2. 选择目标分支和提交对应的成功运行记录，在 **Artifacts** 中下载 `CardGame.apk`。当前工作流直接上传 APK，保留 **7 天**。如果收到的是另行打包的 ZIP，先解压再安装。
3. 可以直接用手机浏览器下载，也可以把电脑上的 APK 传到手机。**不需要 USB 连接、USB 调试或 Android Studio。** 图片、字体和音效已打入安装包，不需要另拷 Windows 版资源。
4. 在文件管理器中打开来自可信构建的 APK，按系统提示安装。若系统要求授权，仅为当前安装来源临时开启权限，安装后可关闭。启动游戏后横屏操作。

### 手机触控

| 操作 | 触控方式 |
| --- | --- |
| 选择路线 | 轻触地图上可以前往的节点。 |
| 攻击敌人 | 按住手牌拖向敌人，确认目标后松手。 |
| 使用防御牌或群体牌 | 将不需要指定目标的牌拖至战场中央松手。 |
| 取消出牌 | 手指不离开屏幕，将牌拖回手牌区再松手。 |
| 查看牌堆 | 单机模式下，等待动画结束，在自己的回合轻触抽牌堆或弃牌堆。 |
| 结束回合 | 轻触右下角「结束回合」，等待敌方行动结束。 |

### 手动生成 APK

有工作流运行权限的维护者可以按需打包。触发方式为 `workflow_dispatch`，**普通提交或合并到 develop 不会自动生成 APK**。

1. 打开仓库的 [Actions → Android APK](https://github.com/jubilux/CardGame/actions/workflows/android.yml)。
2. 点击 **Run workflow**，选择要打包的分支（开发版选 `develop`），确认运行。
3. 进入新生成的记录，核对提交编号。工作流准备 Android 工程并安装工具链，随后执行 `:CardGame:assembleDebug`。
4. 构建成功后，脚本检查 APK 签名、`lib/arm64-v8a/libMyGame.so`、雾港背景及两张选角图片。检查通过后上传 `CardGame.apk`。需要长期保存时，请在产物过期前下载。

### 移植实现与构建环境

游戏沿用桌面端的 C++ 战斗规则和 Cocos2d-x 场景。[Android 工程](proj.android/app/build.gradle) 通过 Gradle 调用根目录的 CMake 工程，由 NDK 编译动态库，并将 `Resources` 作为 Android assets 打包。

| 配置项 | 工作流实际使用的值 |
| --- | --- |
| 构建环境 | Ubuntu 22.04、JDK 17 |
| Gradle / Android Gradle Plugin | 7.5.1 / 7.4.2 |
| 编译与目标 SDK | API 33，最低 API 24 |
| NDK / CMake | 23.2.8568313 / 3.22.1 |
| CPU 架构 | `arm64-v8a` |
| 构建目标 | `:CardGame:assembleDebug`，不编译桌面测试目标 |

**注意本地工程与自动构建的区别**：工作流的 `Prepare Android project (runner only)` 步骤只修改构建机上的临时副本，不会写回仓库。直接打开原始 `proj.android` 工程时，工具链版本、ABI 和画面缩放设置可能不同。要在本地复现相同安装包的构建流程，请在独立副本中先应用该步骤的调整，再按工作流配置 SDK、NDK 和 Gradle。

- **画面适配**：[AppDelegate.cpp](Classes/AppDelegate.cpp) 使用 1280 × 720 设计分辨率。Android 工作流将缩放策略改为 `SHOW_ALL`，等比显示完整画面。屏幕宽高比不同时，边缘可能留黑，以免裁掉手牌和按钮。
- **触摸输入**：[HandLayer.cpp](Classes/Cards/HandLayer.cpp) 监听触摸开始、移动、结束和取消事件。手指松开时判断出牌目标，战斗规则仍由原有逻辑校验。

### 手机端常见问题

| 现象 | 排查方法 |
| --- | --- |
| 找不到安装包 | 核对登录账号、所选分支、构建结果和产物保留期。已过期时请有权限的成员重新运行工作流。 |
| 提示应用不兼容 | 检查系统版本和系统支持的 ABI，确认下载的是完整 APK。 |
| 旧版可以运行，新版无法覆盖安装 | 不同构建的调试签名可能不同。若系统提示签名冲突，先备份需要保留的数据，再卸载旧版并安装新版。卸载会清除应用本地数据。 |
| 构建在准备工程时失败 | 查看日志中的 `expected ...; check upstream changes`，检查工作流预期的配置行与仓库当前文件是否一致。 |

**真机检查**：进入单人战斗，先将牌拖回手牌区，确认能量和手牌未变。再向敌人出牌，检查伤害、能量和弃牌数量。最后结束回合、查看牌堆并返回菜单。构建脚本的文件检查不能替代真机操作测试。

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

## 项目结构

```text
CardGame/
├── Classes/                          游戏源码
│   ├── AppDelegate.*                 引擎初始化与屏幕适配
│   ├── HelloWorldScene.*             主菜单、模式选择与场景切换
│   ├── GameSession.h                 开始冒险与返回菜单的回调
│   ├── Common/                       公共类型、战斗快照与配置
│   │   ├── GameTypes.h               通用编号、枚举、操作指令与返回结果
│   │   ├── GameConfig.h              难度参数、联机端口与开局配置
│   │   └── BattleSnapshot.h          玩家、敌人、手牌与战斗状态快照
│   ├── Battle/                       战斗逻辑与战斗界面
│   │   ├── BattleManager.*           出牌校验、效果结算与战斗状态管理
│   │   ├── TurnManager.*             回合管理
│   │   ├── DeckPile.*                抽牌堆、弃牌堆与手牌
│   │   ├── IBattleEffects.h          战斗效果接口
│   │   ├── EffectResolver.*          战斗效果计算
│   │   ├── BattleScene.*             战斗场景、玩家操作与动画
│   │   ├── BattleHUDLayer.*          状态栏、操作按钮与牌堆查看
│   │   ├── BattleLog.*               战斗日志记录
│   │   └── BattleLogPanel.*          战斗日志面板
│   ├── Cards/                        卡牌、角色、遗物、药剂与手牌交互
│   │   ├── Card.*                    卡牌属性、标签与效果接口
│   │   ├── CardFactory.*             卡牌注册、创建与具体效果
│   │   ├── CardView.*                卡面、费用与可用状态显示
│   │   ├── HandLayer.*               手牌排列、拖拽与出牌交互
│   │   ├── Character.*               角色属性、初始牌组与被动效果
│   │   ├── CharacterSelectScene.*    角色选择与确认
│   │   ├── Relic.*                   遗物定义与触发效果
│   │   ├── RelicManager.*            遗物管理与战斗事件响应
│   │   ├── RelicLayer.*              遗物图标与效果说明
│   │   ├── Potion.h                  药剂属性与效果接口
│   │   ├── PotionFactory.*           药剂创建与效果结算
│   │   └── PotionLayer.*             药剂槽显示与选择
│   ├── Adventure/                    地图、敌人、奇遇与战后奖励
│   │   ├── AdventureManager.*        冒险流程与跨战斗进度管理
│   │   ├── AdventureSceneCommon.h    冒险场景共用的界面工具
│   │   ├── MapManager.*              地图生成、节点连接与路线校验
│   │   ├── MapScene.*                地图展示与路线选择
│   │   ├── AdventureEvent.*          奇遇生成、选项与结果结算
│   │   ├── EventScene.*              奇遇内容展示与选项交互
│   │   ├── Enemy.*                   敌人行动策略与首领变招
│   │   ├── EnemyFactory.*            敌人注册与创建
│   │   ├── Intent.h                  敌人行动意图定义
│   │   ├── EnemyView.*               敌人立绘、血条与行动意图展示
│   │   ├── RewardManager.*           战后选牌、药剂与营地奖励
│   │   ├── RewardScene.*             奖励展示与选择
│   │   └── ResultScene.*             冒险结果展示
│   ├── Network/                      房间发现、消息传输与双人战斗同步
│   │   ├── SocketPlatform.h          跨平台套接字接口适配
│   │   ├── LanDiscovery.*            局域网房间广播与发现
│   │   ├── NetworkManager.*          TCP 连接管理与数据收发
│   │   ├── NetworkMessage.*          消息编解码与数据帧处理
│   │   ├── RoomManager.*             房间成员、角色选择与准备状态
│   │   └── NetworkBattleSync.*       联机操作提交与战斗状态同步
│   └── UI/                           通用按钮、弹窗与操作提示
│       └── UIHelper.*                通用按钮、提示、确认弹窗与音效
├── Resources/                        游戏图片、音效与字体
├── cocos2d/                          Cocos2d-x 引擎源码及依赖
├── proj.win32/                       Windows 平台入口
├── proj.android/                     Android 工程与 Gradle 配置
├── Tests/                            战斗、卡牌、冒险与联机测试
│   ├── BattleTest.cpp                出牌校验、牌堆与回合结算测试
│   ├── CardTest.cpp                  卡牌、角色被动与遗物效果测试
│   ├── AdventureTest.cpp             地图、奇遇、战后奖励与冒险流程测试
│   └── NetworkTest.cpp               网络通信、房间管理与双端同步测试
├── docs/screenshots/            README 中的游戏截图
├── .github/workflows/                GitHub Actions 构建流程
├── CMakeLists.txt                    编译目标与测试配置
└── README.md                         项目说明
```

## 源码导航

| 目录 | 职责 |
| --- | --- |
| [Classes/Common](Classes/Common) | 公共类型、战斗快照与配置 |
| [Classes/Battle](Classes/Battle) | 战斗规则、回合管理、牌堆、战斗场景和日志 |
| [Classes/Cards](Classes/Cards) | 卡牌、角色、遗物、药剂及手牌交互 |
| [Classes/Adventure](Classes/Adventure) | 地图、敌人行为、冒险进度与奖励 |
| [Classes/Network](Classes/Network) | 局域网发现、房间管理、消息传输与战斗同步 |
| [Classes/UI](Classes/UI) | 通用界面组件 |
| [Resources](Resources) | 字体、图像、音效等运行资源 |
| [proj.android](proj.android) | Android 工程、应用清单与 Gradle 构建配置 |
| [Android 工作流](.github/workflows/android.yml) | 手动构建、检查并上传 APK |
| [Tests](Tests) | 战斗、卡牌、冒险和网络测试 |

## 课程知识点与 AI 使用说明

本项目综合运用了《程序设计范式》课程中的面向对象设计、封装、继承、多态、函数模板、STL 容器与算法、异常处理及现代 C++ 资源管理等知识，并在基础功能的基础上加入双人局域网合作、随机分支地图、固定种子复盘、药剂系统及 Android 平台移植等功能。

项目开发过程中借助 AI 进行架构设计、代码调试、界面优化、Android 平台移植及项目文档整理。游戏背景、角色立绘、卡牌插画等美术资源由小组借助 AI 生成并整合。项目组成员负责功能设计、代码审查与修改、模块集成及测试验证，并对最终提交的项目内容负责。
