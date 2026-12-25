# 《无旗》(Hatanashi) 架构与协作契约

负责人（集成者）维护本文件和 `Source/HataCore/Public/Hata/*.h`。功能分支只能按第 8 节（第二章起按第 11 节）列出的归属修改自己领域的头文件；其他接口改动在交付说明里提出，由集成者统一改。

## 1. 分层

| 层 | 位置 | 规则 |
|---|---|---|
| 玩法核心 | `Source/HataCore` | 纯 C++20，不含 UE 头文件，不用异常和 RTTI。UE 与 `Tests/Core` 编译同一份源码 |
| 引擎层 | `Source/Hatanashi` | Actor、输入、镜头、动画、UI、存档文件读写。只适配，不写玩法规则 |
| 数据 | `Content/Data/**/*.json` | 唯一数值与文本来源，UTF-8，由核心的加载器读取；打包时以 UFS 方式随包 |
| 资产源文件 | `SourceArt/` | Blender 脚本、FBX、CC0 贴图。`.uasset` 只能由编辑器导入脚本生成 |
| 工具与测试 | `Tools/`、`Tests/`、`Build/Scripts/` | 可在无引擎的机器上运行的检查放 `Tests/` |

固定 60 Hz 步进。核心在地面平面上以米为单位；引擎层乘 100 换算为厘米。核心给出期望速度，胶囊体移动与碰撞由引擎完成后写回。

## 2. 分支与文件归属

每个分支只改自己名下的路径，二进制资产一律只由一个分支产出。

| 分支 | 可写路径 |
|---|---|
| `feat/combat` | `Source/HataCore/Private/Combat*.cpp`、`Content/Data/combat/`、`Tests/Core/test_combat*.cpp` |
| `feat/ai` | `Source/HataCore/Private/{Ai,Enemy,Boss}*.cpp`、`Content/Data/{enemies,bosses}/`、`Tests/Core/test_ai*.cpp` |
| `feat/run` | `Source/HataCore/Private/{Run,Save,PlayClock}*.cpp`、`Content/Data/run/`、`Tests/Core/test_run*.cpp` |
| `feat/audio` | `SourceAudio/`、`Tools/Audio/`、`Docs/AUDIO.md`、`LICENSES/assets.csv` 中自己的行 |
| `feat/narrative` | `Source/HataCore/Private/Narrative*.cpp`、`Content/Data/narrative/`、`Docs/STORY.md`、`Tests/Core/test_narrative*.cpp` |
| `feat/art` | `SourceArt/`、`Tools/Art/`、`Docs/ART.md`、`LICENSES/assets.csv` |
| `feat/build` | `Source/Hatanashi/`、`Source/*.Target.cs`、`Config/`、`Build/`、`Tools/Editor/`、`Tools/QA/`、`.github/`、`README.md`、`Docs/QA.md` |

## 3. 命名

- 数据 id：小写蛇形，带类别前缀：`enemy_`、`boss_`、`move_`、`boon_`、`room_`、`ch1`…`ch5`、`line_`、`flag_`、`clue_`。发布后不改 id，存档依赖它们。
- UE 资产：`SM_` 静态网格、`SK_` 骨骼网格、`M_`/`MI_` 材质、`T_<名>_{D,N,ORM}` 贴图、`A_` 动画、`S_` 音效、`L_` 关卡、`WBP_` 界面。目录 `Content/Hata/<类别>/`。
- 目录类别：`Meshes`、`Textures`、`Materials`、`Audio`、`Layouts`、`Maps`。由 `Tools/Editor/import_assets.py` 生成的 `.uasset` 不手改；归集成者提交。
- 关卡一章一图；`L_Boot` 只用于最小启动验证。

## 4. 晋升与战斗决策

| 身份 | 解锁 | 新决策 |
|---|---|---|
| 农民 | 镰刀与竹枪、闪避、完美闪避 | 何时放弃进攻去闪 |
| 足轻 | 架枪（Brace） | 站住迎击冲锋，还是让开 |
| 武士 | 弹刀（Guard 起手窗口） | 冒险弹开以破架势，还是保守闪避 |
| 旗本 | 立旗 | 守住旗下增益区，还是放弃阵地 |
| 大将 | 采配 | 有限军令用于齐射、突击还是护卫 |

预警颜色必须同时有形状或音效区分：普通、重击、不可挡、不可闪、冲锋、投射。

## 5. 故事骨架（细节见 `Docs/STORY.md`）

- 舞台：架空的汐鸣国。主角左吉，葛叶村农民。秋收前夜，一支不打旗号的军队烧村，把村民掳去筑城，妹妹阿铃在其中。
- 开场即明的目标：把阿铃带回家。
- 死亡的解释：村子被从检地账和过去账上一并抹去。左吉死后到了渡口，摆渡的比丘尼寂舟查不到他的名字，不能渡他，只能送他回来。
- 贯穿冲突：每次晋升都让他更接近下令者，也让他更像下令者；身份越高，名字越完整，渡口就越可能收下他。
- 主线 Boss：① 鬼面组头·权藏（诱其长枪卡住）；② 铁炮头·玄斋（装填节奏与掩体）；③ 双刀·朔与望（交替弹刀节奏）；④ 赤甲骑将·绯垣（争夺军旗）；⑤ 国主·黑汐严景（调兵，并使用左吉学过的全部决策）。
- 结局明确：左吉击败严景，把葛叶村每个人的名字写回账册。亡者得以渡河，阿铃回家，他自己从此也会真正死去。
- 隐藏关：第一章「枯井下的地藏」，第三章「无名冢」。都由可发现的线索进入，不挡主线。

## 6. 质量样板范围

第一章，目标 20–30 分钟：一个据点（渡口荒寺）、至少 3 种敌人、权藏完整 Boss 战、枯井隐藏路线、至少一次「失败 → 回据点 → 再出发」的新对话。样板在编辑器外的打包版本里通过后，才扩到第二至五章。

## 7. 状态用语

- 「已实测」：写明平台、构建号和命令，附日志。无头模拟只能证明规则正确，不能证明手感、画面或时长。
- 「未验证」：代码写了但没在目标平台跑过。未经引擎编译的 UE 代码一律属于此类。
- 首次通关时长只接受真人首次试玩记录，机器人模拟只能标为「估计」。

## 8. 第二轮接口决定

**头文件归属**：`Combat.h`、`Boons.h` 归 `feat/combat`；`Ai.h` 归 `feat/ai`；`Run.h` 归 `feat/run`；`Narrative.h` 归 `feat/narrative`；`Types.h`、`Json.h` 仍归集成者。各领域可以有私有头文件 `Private/*Shared.h`。

**枯井线索只有一套**，任意两条即可开门，按存档永久累计，死亡不丢：

| 线索 | 来源 | 玩家看到什么 |
|---|---|---|
| `clue_ch1_jizo_facing` | `room_ch1_temple_ruin` | 系红围兜的地藏不朝路，朝着一口井 |
| `clue_ch1_well_rope` | `room_ch1_sister_house` | 井早就干了，井绳却是新磨的，桶底是干的 |
| `clue_ch1_nun_hint` | 据点里寂舟的对话 | 她提到有个孩子没有来渡口 |

- 计数规则只存在于 `RunDirector::SyncClues()`：够数时给 Profile 写入 `flag_ch1_well_open`。`Begin`、`Enter`、`FindClue` 会调用它；据点在 `MarkSeen` 之后调用它。剧情数据只读这个 flag，不自己计数。
- 隐藏房间 id 是 `room_ch1_dry_well`，`requiresFlag` 是 `flag_ch1_well_open`。

**战斗**
- `KitDef` 与 `LoadKits`、`ApplyKit` 负责按身份给招式、架枪许可和弹刀窗口；未获许可的架枪由核心拒绝。
- 格挡要有代价：格挡命中消耗气力，格挡时不恢复架势，气力耗尽时破防。
- 任何敌人都不能被单一按键循环锁死；硬直结束后有短暂的硬直免疫。
- 投射物对外可见，并可由引擎层在碰到掩体时移除。

**恩赐**：行为由 `Boons.h` 的 `BoonEffects` 实现，通过 `CombatHooks` 接入 `CombatWorld`。`ImplementedBehaviours()` 是唯一清单；内容加载时拒绝清单之外的行为 id。

**单局与存档**：`LoadRunContent` 另收 `RunCatalog`（敌人威胁值与已实现的行为清单），威胁值只来自敌人数据。`RunState` 保存 `visitedRooms`、`rewardTaken`、`activeTicks`；`Profile` 保存 `lastRun`。

**代码产生的 flag**：`flag_<章>_cleared`、`flag_ch1_dry_well_found`。`fact_` 开头的是叙事选择器即时计算的条件，不写入存档。

**死亡规则**：只有还有事没做完、并且敢再走一次的人才能从渡口走回去。与市、嘉平和孩子留在渡口，是因为他们各自停下了。

**通关后重玩第一章**：是左吉在渡口把那几天讲给孩子听。权藏在故事里可以再次出现，但旧的未听台词不再触发。

**用字**：简体用「账」，不用「帐」。

## 9. 第三轮：引擎层分工（第一章可玩版本）

契约类已能在 UE 5.8.4 下编译，桩代码由归属分支替换。公开函数的签名只由集成者改；归属分支可以自由增加私有成员、私有类和文件。

| 分支 | 引擎层文件 | 其他路径 |
|---|---|---|
| `feat/game` | `HataSession`、`HataArena`、`HataFighter`、`HataCharacter`、`HataGameMode`、`HataFlow*`、`HataAutoplay*`、`HataSmoke`、`SmokeChecks`、`SmokePicture` | `Config/`、`Build/`、`Hatanashi.Build.cs` |
| `feat/ui` | `HataScreens*`、`HataUi*` | `SourceUi/`、`Tools/Editor/import_ui.py` |
| `feat/anim` | `HataFighterVisual*`、`HataAnim*` | `SourceArt/anim/`、`SourceArt/scripts/anim_*.py`、`Tools/Editor/import_anim.py` |
| `feat/feedback` | `HataFeedback*`、`HataFx*` | `SourceAudio/`、`Tools/Audio/`、`Tools/Editor/import_fx.py`、`Docs/AUDIO.md` |
| `feat/levels` | `HataRoom*` | `SourceArt/rooms/`、`Tools/Editor/build_rooms.py`、`Tools/QA/validate_rooms.py`、`Content/Hata/Maps/` |
| `feat/characters` | 无 | `SourceArt/`（`anim/`、`rooms/` 除外）、`Tools/Art/`、`Docs/ART.md` |
| `feat/rules` | 无 | `Source/HataCore/`、`Content/Data/`、`Tests/`、`Docs/STORY.md` |

- 集成者独占：`HataMarker`、`HataUnits`、`Tools/Editor/import_assets.py`、`LICENSES/`、已提交的 `Content/Hata/{Meshes,Textures,Materials,Audio,Layouts}`。
- 各分支可以在自己的 worktree 里生成 `.uasset` 用于测试，但只提交源文件和生成脚本。生成结果由集成者统一重做、登记授权并提交。例外：无。

**地图**：每个地点一张，`/Game/Hata/Maps/L_Hub` 和 `/Game/Hata/Maps/Ch1/L_<房间 id 去掉 room_>`，例如 `L_ch1_burnt_paddy`。用 `OpenLevel` 切换，跨图状态只在 `UHataSession`。

**房间约定**：地面高度 Z=0 附近、可走区域连通；战斗区直径 14–24 米；每张图恰好 1 个 `PlayerStart`，战斗房至少 6 个 `EnemySpawn`，非 Boss、非据点图恰好 3 个 `Door`；可藏身或能卡住长枪的实体都有 `Post` 标记和碰撞。据点有 `Npc` 标记：寂舟、与市、嘉平、孩子，以及 `Door` 一个（出发）。

**固定步进**：`AHataArena` 以 60 Hz 推进核心，渲染帧之间插值；一帧最多补 4 步。换算只通过 `HataUnits`。

**无人值守测试**：`-HataAutoplay=<slice|boss|death|save|damage|ch<n>|save_ch<n>|ferry_ch<n>|ending|game>` 在真实打包程序里用机器人走真实流程，输出 `HATA_AUTOPLAY` 行，结束码 0 表示通过。它证明流程能走通，不证明好玩，也不能作为首次通关记录。

**动画许可**：不使用 Epic 模板或示例动画，除非委托人确认授权。只用自制或许可明确的 CC0 动作。

## 10. 第四轮：样板返修（独立审查之后）

审查覆盖代码、实录、演出、剧情和委托逐条对照，共 77 条结论，73 条被第二人确认。四条分支并行返修，地图仍只由一条分支保存。

| 分支 | 负责 |
| --- | --- |
| `fix/flow` | `HataFlow*`、`HataSession*`、`HataScreens`、`HataUi*`（`HataUiHud.*` 除外）、`HataCore` 的 Run/Save/PlayClock/Narrative、剧情与局内文字 |
| `fix/rooms` | `SourceArt/rooms`、`build_rooms.py`、`validate_rooms.py`、全部 `.umap`、`HataRoom*`、环境材质与植物 |
| `fix/fights` | `HataFx*`、`HataFighter*`、`HataAnim*`、`HataCharacter`、`HataArena*`、`HataUiHud.*`、`HataCore` 的战斗与 AI、动画脚本 |
| `fix/people` | 角色模型、皮肤、发与衣料，`HataFighterVisual.cpp` 里只改 `BodyRows` 表（现在是 `Content/Data/bodies/`，见 11.2） |

**新接口**

- `EHataMarker::Look`：左吉独自谈论的东西。`Id` 是那段对话第一句的编号，为空表示本房间所有此类对话；位置就在东西本身上。
- `AHataFighter::BreakMask()`：权藏的面具裂成两半落下，露出脸；对别人什么也不做。由流程在 `line_ch1_gonzo_defeat_06` 时调用。
- `AHataArena::LastWords(Id, bOn)`：倒下的人坐起来说完最后的话。
- `/Game/Hata/Materials/MPC_HataView`：向量 `PlayerSpot`、`LockedSpot`，胸口的世界坐标（厘米），`W` 为 1 时有效。道具母材质据此让挡在镜头前的东西变淡；战斗分支每帧写入，集合不存在时什么也不做。左吉背上卷着的旗也用这一套，只在它真的横在镜头和锁着的人中间时才换料子（`UHataFighterVisual::LetThrough`）：`Tools/Editor/banner_sieve.py` 给那面旗的每种材料做一份 `_Fade`，跟房间里的放在一起。旗的材料换了要重跑它。
- `FHataUi::ShowDialogue(Lines, Done, Began)`：`Began(int32)` 在每一句开始时调用，镜头据此转向说话的人。
- 新人物的模型编号：`npc_hiiragi`（柊木）、`npc_otsune`（阿常）、`npc_peddler`（行商）、`npc_porter`（民夫）、`npc_sakube`（作兵卫）、`npc_charcoal`（烧炭人）。模型不存在时流程沿用借来的身体。

**程序参数**（只给测试用）：`-HataAutoplay=<slice|boss|death|save|damage|ch<n>|save_ch<n>|ferry_ch<n>|ending|game>`（`save_ch<n>` 启动四次：打到一半退、领完奖退、在渡口退，再查；`ferry_ch<n>` 打完那章回渡口再挑一章；`damage` 是坏掉的存档）、`-HataAutoplayFast`、`-HataSeed=N`、`-HataQuality=<0..3>`、`-HataMovie`、`-HataAutoplayProfile`、`-HataAutoplayLocks`（每一仗都锁定，不只是 Boss）、`-HataAutoplayLooks`（锁定以后手还不停地把镜头往那人身上拨；2026-12-25 以前机器人一直这样，那以前录的影片都是这样的镜头）、`-HataViewCheck=<名字>`（量锁着的人有没有被左吉挡住，也量这样看要赔上什么：镜头多陡、别的敌人有几个出了画面；连同 `-HataViewKeep`、`-HataViewPlay` 和只拍某几步的 `-HataViewShots`，用法写在 `HataViewCheck.h` 里）、`-HataRoomShots=<json>`。打包脚本用 `--autoplay` 逐个跑；`boss:real` 表示按真实时间跑。

`Config/DefaultGameUserSettings.ini` 决定第一次启动时的画质；玩家改过之后以他自己的文件为准。

## 11. 第五轮：第二章的接口（W0）

设计在 `Docs/DESIGN.md`，包的内容、依赖和验收在它的第 8 节；这里只写接口、文件和归属。与第 8.1 节草图不同的地方和原因，也记在那一节末尾。

**标记的读法。** 注释里的 `[W1]` 这类标记表示：已声明，数据里写了也会读入和检查，但**还没有作用**，由方括号里的包填上。默认值都是「不改变任何事」，第一章一个也没有用到。填好一项就删掉它的标记。

### 11.1 规则接口

| 头文件 | 现在就能用 | 已声明，未填 |
|---|---|---|
| `Combat.h` | `InFight(f)`（没死、没躺、没退出）；`Fighter::out`；`SetTeam`（丢掉缓冲的命令、正在出的招和飞着的箭；本来就不分敌我的弹丸、罐子、射道照旧）；`FallTogether`（首领倒下，这一边的人跟着倒，`out` 的不倒）；`Raise`；`MoveDef` 的 `blockOnly` `blockScale` `unbroken` `harmsAll` `innerRadius` `push` `hold` `slow` `keepsGuard` `guardOpen` `breaks` `blast`；`FighterDef` 的 `heavyParry` `guardPostureScale` `guardFullFrom` `guardMoveScale`（举着刀走移速的几成，默认 0.4） `counter` `cover` `downTicks`；`Phase::Held`、`Phase::Down`、`Fighter::undying`；`RecoveryTick(f)`（收招走到第几刻）、`MayFollow(f, 刻)`（现在该不该接下一刀）；`Fighter::postureTaken`、`parryTaken`（给脑用：吃几成架势、被弹吃几成）；`AddProp`、`AddHazard`、`Props`、`Hazards`、`FindProp`、`FindHazard`、`RemoveProp`、`RemoveHazard`、`LandProp`，物件和危险地面随时间变化；`Contact::hazard`；`Covers`（只看形状）与 `Endangers`（真的会不会挨打，算上掩体）；`WorldEvents()` 与 `CombatHooks::OnWorldEvent`；`EndedShots()`（上一步停下的弹丸，`position` 是停下的地方）；`DefenceAim`、`HasMet`；`SetPoints`、`Points`；步与步之间也能用的 `Inflict`、`Break`；`Command::slow`、`distance`；`LoadProps`；`KitDef::maxHealth` | **W1**（第四章开工时）：`CommandKind::Plant`、`Order`，`Command::order`；`KitDef::canPlant`、`canOrder`；`PropKind::Banner` 的效果；`WorldEventKind` 的 `Banner…`、`Order…`、`AllyFell` |
| `Ai.h` | `EnemyDef::tuning`、`BossDef::tuning` 与 `Tuned(tuning, 名字, 默认)`；`BossRole::Special`；`SummonDef::state`；`BeatClock`（`On(刻)`：这一刻正好是一拍）；`AttackTokens`：`SetCapacity`、带招式和带整串的 `TryAcquire`、`Keep`、`Holds`、`Drum`；`AttackersAllowed`（2 加玩家的旗加 `extra`，1 至 4）；`ChooseTarget`（帮玩家的人找最近的敌人，不在两人之间来回换）；`BossDef::members`、`AddBoss`、`BossBody`；`counterState`；`RegisterMechanic`、`FindMechanic`、`MechanicDef`；`EnemyDef::ground`；`BossDef::counterHint`；`VolleyRound`、`VolleyLanes`；玄斋的三个机制（`BossGensai.cpp`），和 `GunRows(Boss 数据, 记忆, 世界)`：每一列枪下次何时点火、何时放、三声数到第几声、是不是哑了，血条下的三格和声音照它画；`AiShared.h`：`TurnTowards`（自定转速地瞄）、`EndSwing`（当场收住自己的招）、`SideSpot`、`NextInString`、`Clashes`、`LeaveFight`，和 11.3 里写脑用的一套（`Attend`、`TakeTurn` 等）；`EnemyCh2.cpp` 的三个脑（**W3a**）：竹束手、铁炮足轻、焙烙手 | — |
| `Encounter.h` | `EncounterDef` 的读入与检查：每种目标要哪些数写在头文件里，少一个、多一个都拒绝。`stand_guard`、`warn`、`bell`、`settle` 整个能玩（后两种见 12.3） | `seize` `rearguard` 只读入：`Start` 之后 `State().running` 是 `false`，那一间照普通的一仗打。第四章的包来填 |
| `Run.h` | 全部：拍、编队和牌组（`deck`、`budgets`、`ground`）、`halfDepth`、`risks`、`Plan()` 的波次与加强的人、`FightWon`、`EncounterDone`、`PassBossPhase`、`StartOffers` 与 `TakeStart`、`SetBaseHealth(血, 扶一把)`、`ChapterFails`、`HelpingHand`；`RoomDef::heals` 与 `healsText`（Boss 房：进门先养伤，写在门上）；新成员都进存档，第 3 版，读得了 1、2 版。这些从第二章起才有作用，第一章逐刻不变。编队牌组里，他在哪儿都没打赢过的编队排在前面，直到合适的不到两组（`RunFights.cpp`，不改存档） | `RunState::orders`、`fallen` 与 `Profile::roster` 只存取，第五章才有人写 |
| `RunLog.h` | 全部 | — |
| `Narrative.h` | 全部：`ChapterStory`、`LoadChapterStory`；台词的 `minChapterFails` `minPhasesPassed` `phase`；场景 `room_enter` `veteran` `encounter_left` `encounter_door` `boss_phase`（各在什么时候问，写在 `SelectScene` 上面）；`fact_veteran_beaten`、`fact_helping_hand` | — |
| `Boons.h` | 行为掩码 64 位；足轻的五种行为 `near_miss_damage` `gap_run` `cover_breath` `brace_fire` `kicked_pot`；`Grazed()`（数药正在等下一击，给界面用） | **W5**：武士起的新行为 |

还没有建的文件，由归属的包自己建：`Banner.cpp`、`Orders.cpp`（W1），`EnemyAllies.cpp`（W1b，和旗、令同一轮）。

**引擎已经做的**：章节、身体、人物、渡口的字、Boss 的说话人都从数据读；第一章通关后，渡口的门问去哪一章；`SetBaseHealth(身份的血, 扶一把)`；计时归进行中的一章；房间记录。第二章起（W11）：场地交给核心，立着的物件画出来、碎了收走；波次、加强的人、多一个名额；`FightWon` 回的血、`PassBossPhase`、出发三选一；有目标的房间；五个新场景；几个身体的 Boss；己方身体；用 `DefenceAim` 转身。代码里没有章节的名字，第三到第五章只要有数据就照样走。
**引擎还没做的**：旗和令（第四、五章，和 `Banner.cpp`、`Orders.cpp` 一起）；`bell` `seize` `rearguard` `settle` 的事件只转给声音，没有画面。

**引擎这边的约定**（W11）：
- **掩体网格的标签**是组件标签 `HataCover`，只加在除了掩体什么也不装的组件上。弹丸和罐子的扫掠跳过整个组件；人的扫掠照旧撞上它。中心落在标记上（差得不超过 40 厘米和标记半径的一半里较大的一个）的那一件，核心说它碎了就收走。地图没带网格的，由 `Content/Data/combat/things.json` 决定用什么：按标记的 `Id` 写 `mesh`、碎了以后的 `broken`（没有碰撞）、转多少度 `turn`；网格还没有时用一根素柱子代替。火药桶、火绳架、桩也这样来，不用地图带网格；地图带了就用地图的。火绳架由玄斋第一次思考时交给核心，可他开打以前先说话，所以网格在画面亮起以前就摆好，核心要的时候认领；第一步以后还没人认领的收走。
- **一帧里的世界事件**问 `AHataArena::FrameEvents()`：`CombatWorld::WorldEvents()` 只留最后一步的，一帧可以走四步，直接读会漏；帧数高的时候有的帧一步也不走，那一帧这里是空的，每件事只报一次。
- **打赢以后没有东西再伤左吉。** 从 `OnQuiet` 的下一步起（Boss 倒下也是），引信照样烧完、照样炸，飞着的箭和弹丸到他身上就没了，都不算伤。所以 `Quiet()` 为真以后不会再有 `OnPlayerDied`。
- **Boss** 问 `BossStands()`（还站着的那个身体，血和架势是大家的；倒了是空）、`BossBodies()`、`BossMemory()`，不要用编号 1。
- **波次**：`StillToCome()` 是还没进场的人数。后来的人的身体在入场变黑时就做好了，藏着；同时活着的最多 7 个（连玩家），Boss 房 6 个，满了就在外面等。
- **回到打赢的房间**：存档里除了「赢了」（`ENote::Won`），还记着「话说完了」（`Told`）和「那个人跑了」（`Fled`），都是这一间房的，`ForgetRoom` 一起忘掉。所以关掉再进，门直接开，话不重说，跑掉的孩子不回来。话没听完就关掉的，再进来从头听。
- **打完以后走进来的人**（`story.walkUp`）：说完就走的记在 `SeenOff` 里，这一场不再叫回来；来的不止一个时，整段说完（跳过也算）就只剩左吉一个人站在升身份的画面后头。
- **边打边说的话**：`UHataScreens::ShowSaid(谁, 什么, 几秒, 在谁头上)`（第四个可以不写，字就在画面下方），不停下游戏，也不等按键。`HataFlow::SayAside` 把一个场景排成队，一句接一句；开着别的屏时等着。`encounter_left`、`encounter_door`、`boss_phase` 是对刚发生的事的回答，先叫 `MakeWay`：排着的旧话作废，屏上那句站满 1.5 秒就让开。日志里 `aside` 是排上了，`said` 是真说出来了；第一句没说出来的场景不算听过。

**规则填好以后，别的包要知道的**（W1）：
- **收招用 `RecoveryTick(f)` 量，不用 `phaseTick`；接下一刀问 `MayFollow(me, 刻)`。** `unbroken` 的招把停住的刻从收招里扣掉，起手和出刀时停的也算，所以收招一开始就可能已经过了那一刻。脑要在 `cancelFrom` 或收招末尾接下一刀，就在 `RecoveryTick(me) + 1` **第一次不小于**它的那一步交命令，下一刀才落在原刻；写成「等于」，玩家砍进来一刀，连招就断。`MayFollow` 就是这个判断，每个脑都用它：没有欠刻的招仍只在等于的那一步为真，第一章不变。欠刻的招从那一步起一直为真，决定不接的脑自己记住。
- **罐子碰墙归引擎。** 每次 `Step` 之前，把每个还没落地的 `Pot` 从 `position` 扫到 `position + velocity * kFixedDt`；碰到墙就 `LandProp(id, 碰到的地方)`，落点圈跟着过去。核心里它走直线，画面上的抛物线由引擎加。
- **爆炸只存在一步。** 读到 `HazardStruck` 时它已经不在 `Hazards()` 里了，圈有多大看 `WorldEvent::radius`，是射道还是圈看 `lane`，伤不伤人看 `harms`。只亮一刻的射道也是这样。罐子和火药桶不报 `HazardWarned`；别的危险地面在它的第二步报（第一步刚放下，`test_ch2_interfaces.cpp` 要求那一步什么也不报）。
- **没有打人的人。** `CombatEvent::attacker` 和 `Contact::attacker` 可以是 `kNoFighter`：没有主人的射道，或者被自己的罐子炸到。`Contact::hazard >= 0` 时 `moveIndex` 和 `swing` 都是 -1。
- **手持的盾**是 `carrier` 等于他、`tag` 为 `shield` 的掩体，核心每步把它放到他身前；人出局它就不见，不报事件；被叫起来时带着原来的耐久回来。

**效果和声音已经画好、播好的**（W13，见 `AUDIO.md` 第 3、9 节）：射道、地圈、着火的地面、焙烙玉（连罐子本身）、火药桶的引信和爆炸、掩体与火绳架的受弹和碎裂、枪口、铁炮锁定、大筒、报数、各房间的环境音和音乐。都从 `Props()`、`Hazards()`、`WorldEvents()` 自己读，引擎不用传。引擎做两件：画出立着的物件（掩体、桶、架、桩），打碎后收走；每条 `EncounterEvent` 之后调 `UHataFeedback::Encounter`。读世界事件用 `AHataArena::FrameEvents()`。

**界面已经画好的**（W12，`HataScreens.h`）。HUD 自己从 `AHataArena` 读得到的不用传：被叉住、被绳缠住、竹束和火绳架还剩多少、数药、新的预警记号、地上的道和圈（教学条）。读不到的由引擎推给它，每帧调一次也不要紧；换了场地（`ShowHud` 换了 `Arena`）就清空：

| 调用 | 什么时候 |
|---|---|
| `UHataScreens::DoorOf(Session, Choice)` | 填好一扇门的全部：名字、报酬、险的字、守着的人。`HataFlow.cpp` 的 `Describe` 每项只剩这一句 |
| `UHataScreens::ChapterOf(Session, Id)`，`ShowChapters(Doors, Done)` | 渡口选章。`Done` 和 `ShowDoors` 一样，-1 是先不走 |
| `ShowStart(Cards, bMayLeave, Done)` | 第一扇门以前，`StartOffers()` 不空时；选中的交给 `TakeStart(id)`。这时出发还只是预演（走进第一扇门才存），所以传 `true`，-1 是先不上路 |
| `ShowPrompt(Text, bHold)` | 要按住的地方（敲门）传 `true`：写「按住」，下面一条线照 `ShowGoal` 给的 `progress` 走 |
| `ShowGoal(&Room.encounter, Director.State())` | 有目标的房间，每次 `EncounterDirector::Step` 之后；`bell`、`settle` 也认。打完传 `nullptr`，`running` 是 `false` 也算没有 |
| `ShowGuns(hata::GunRows(Boss, 他的 BrainMemory, 世界))` | Boss 在场时，每次 `Step` 之后；空的就不画。数字是绝对的刻，界面自己和 `World()->Now()` 比 |
| `FHataUiSettings::Get().bHelpingHand` | 设置里的「扶一把」：`SetBaseHealth(身份的血, 开着 ? HelpingHand(...) : 0)` |
| `FHataUiSettings::Get().bParryWords` | 设置里的「弹刀早晚」（ini 里 `ParryWords`）：关了就不写「早了」「晚了」 |

教学条多了四条，旗的名字是 `flag_lesson_heavy`、`flag_lesson_lane`、`flag_lesson_blast`、`flag_lesson_brace`。致谢在标题里自己开关，`EHataTitle` 没有变。暂停里的「记号」页读 `flag_sign_<名>`（`HataUiSigns.h`）：HUD 每帧看场上有什么记号，头一回见到就写进存档，引擎不用传。加一种新的记号或地面形状，要在 `HataSigns::In` 里认它，并写一行说明。Boss 的血条画给 `BossStands()` 那一个，`BossBodies()` 里的都不另画小血条：两个身体共用一条。

**谁把场地交给核心。** 每间房都一样，在第一次 `Step` 之前：
1. 全部 `Point` 标记变成 `PointDef`，用 `CombatWorld::SetPoints` 交一次；有目标的房间，同一张表再给 `EncounterDirector::Start`。
2. 每个 `Cover` 标记变成一个掩体：`AddProp`，`hits` = `Order`，`radius` = 标记的 `Radius`（`room_plan.py` 取网格较长一边的一半，房间文件可以用 `r` 改）。标记的 `Id` 是 `combat/things.json` 里的一行：打得坏的写 `bamboo`，打不坏的写 `stone`。这个 `Id` 在 `combat/props*.json` 里也有一行、种类是 `cover` 的（现在只有第三章的 `shelf`），再从那里拿 `posture`：刀也砍得坏；`Order` 是 0 的照旧什么也打不坏。标记立在网格占地的正中，离网格枢轴不超过 0.5 米，打坏时靠这个距离找到该收走的那一个。`keg` 点变成火药桶，数字在 `combat/props.json`。
3. 只有 Boss 才用的东西由他的脑自己放：玄斋第一次思考时按 `lane` 点记下射道，按 `rack` 点 `AddProp` 火绳架（40 架势来自他的 `tuning`）；射道每轮用 `AddHazard` 放，`cause` 是 `gensai_row_1` 至 `_3`，说明是哪一列。引擎不替他放。`lane` 点的半径就是射道的半宽，没写算 2 米；不是正好五条就没有齐射，没有 `rack` 点就没有哪一列能弄哑。三段放大筒前，他脚下的火光也由他的脑放：一个地圈，`cause` 是 `move_gensai_cannon`，和炮同一刻。隔着石垛扔的焙烙是 `carrier` 为他的 `Pot`，台上丢来的没有 `carrier`。

**挡枪的只有一处。** 有 `Cover` 标记的东西由核心挡：弹丸、射道、大筒碰到它，扣它的 `hits`。引擎的扫掠（`HataArena` 的 `SweepShots`）必须跳过这些网格，否则弹丸在核心数到这一下之前就没了，竹束永远打不坏。所以这些网格的组件（不是 Actor）都带标签 **`HataCover`**，由 `build_rooms.py` 加上（引擎怎么用它，见上面「引擎这边的约定」）；带标签的组件里只有掩体，同一种网格不当掩体用时另成一个组件，W11 可以整个组件跳过。墙、地面、没有标记的柱子照旧归引擎。

**掩体对谁有用。** 一发：碰到的第一个掩体停下，扣 1。射道：`Endangers` 说在掩体后面的不挨打；那个掩体每轮扣 2。爆炸：不挡，圈里的掩体直接碎。普通近战：不挡，也不伤掩体（`hits` 只算枪炮和爆炸）；架势类的物件（火绳架）才挨刀。掩体写了 `posture` 的（册架，90）两样都算、各算各的：枪炮扣 `hits`，对面的刀按架势伤害累计到 `posture`，哪一样先满都碎；自己人的刀不伤它。`breaks` 大于 0 的招（大筒）当一炮算：扫到的每个掩体扣这么多，扣完还立着的，后面的人不挨打。画射道、判定、脑、程序都问 `Endangers`，不要自己另算。

**脑对自己动手。** 脑在两次 `Step` 之间运行，可以对自己的身体用 `Inflict`（失血、加架势）和 `Break`（破防，长短自己定，例如走火 240 刻），用 `EndSwing` 收招；自己的招带着架势（`MoveDef::keepsGuard`）时，用 `Action::open` 把它暂时放下。它们的事件算进接下来的那一步，读事件的人不会漏，也不会读两遍。对别人不许这样做。

**看过了没有。** `seenRooms` 记活着离开的房间，由下一次 `Enter`（最后一间由 `DefeatBoss`）写入：死在拍里、中途放弃，下一局还会遇到这一拍。`FightWon` 记打赢的人和编队。

**有目标的房间，引擎按这个次序做。**
1. `Enter`，问场景 `room_enter`，然后 `EncounterDirector::Start(目标, 点, Spawns(), threatCosts, 种子)`。
2. 看 `State().running`。`false`：照普通的一仗，`Plan()` 的敌人立刻站在场上。`true`：场上先没有敌人，`Plan()` 的敌人和波次都不用，人只跟着 `Wave` 事件来，10 秒内要进场。
3. 每次 `CombatWorld::Step` 之后调一次 `Step`。门口按住交互时调 `Press(点, true)`，松开调 `Press(点, false)`；`Open(点)` 说这扇门还敲不敲得。
4. `Left` 问场景 `encounter_left`，`Knocked` 问 `encounter_door`。`Ignite`、`Volley`、`Count` 只有画面和声音：射道由 `point` 那一端画到 `Order` 加一的另一端，不要 `AddHazard`，它不伤人。
5. `Done` 之后房间才算安静：`EncounterDone(well)`，再 `FightWon(来过人没有)`，再问场景 `room`。`Take` 以后再问一次 `Offers()`，报信全开时还有一次。

**有「认得他的人」的房间**（`Plan().veteran` 不是 -1）：开打前问场景 `veteran`。交给 `SelectScene` 的 `last` 是 `Profile::lastRun` 的副本；那个人若不是 `lastRun.killedBy` 那一种，先把副本的 `killedBy` 清空，不然他会认下别人干的事。

### 11.2 数据文件

| 位置 | 内容 | 新章节怎么加 |
|---|---|---|
| `Content/Data/run/` | `doors.json`（门上的字，全局唯一）、`chapter<n>.json`、`boons_<身份>.json` | 加文件即可，目录里全部读入。恩赐的次序由 `CombatBoons.cpp` 的清单决定，与文件无关；新行为加在清单末尾，否则旧章节的三选一会变。从某一章起才出现的恩赐写 `fromChapterId`（足轻的五个在 `boons_chapter2.json`）。旧恩赐从第二章起换了数的写 `laterDescription`，要显示恩赐的字一律问 `BoonText(content, profile, boon)`，不直接读 `description`。章数据的 `hardHeal`：打赢险门、精英或老兵后回多少血，0 就照旧 |
| `Content/Data/enemies/`、`bosses/` | `{"enemies": [...]}`、`{"bosses": [...]}`，每章一个 | 同上 |
| `Content/Data/narrative/` | 台词；同一文件里的 `story` 是这一章的目标（半路上他要的换了，就再写 `nextGoalFlag` 和 `nextGoal`；此刻该显示哪一个问 `GoalNow`）、出发的字、会走上前的人、Boss 的说话人、线索的字（字段见 `Narrative.h` 的 `ChapterStory`） | 同上；没有 `story` 的章，渡口的门上只写「上路」 |
| `Content/Data/combat/` | `player_moves.json`；`props.json`、`props_chapter3.json`：标记里点名的东西（`keg`；第三章的 `shelf`）的半径、耐久、伤害、引信，一个 `tag` 一行，字段名就是 `PropDef` 的成员名（分成两个文件，是因为第二章的测试钉死了前一个里只有火药桶）；`things.json`：地图没带网格的东西长什么样（字段见 11.1「引擎这边的约定」） | 加一行 |
| `Content/Data/bodies/` | 谁穿哪个身体、站哪套姿势、拿什么、缺的招先借哪段剪辑（字段见 `HataBodies.h`）。不打仗的人在 `states` 里写 `hides`，场上有敌人活着时就演那一段（杉野名主和村人蹲下），打完再起来。`player.json` 是左吉和基本姿势 | 每章一个。规则从不读它 |
| `SourceArt/rooms/kits/<名>.json` | 构件清单，由 `build_room_kit.py` 生成 | 加 `scripts/room_kit_<名>.py`（里面是 `KIT = {...}`），按文件名找到。自己的材质写 `kits/<名>.materials.json`，不动 `shared.json` |
| `SourceArt/scripts/anim_style_<名>.py` | 一套姿势：`STYLE` | 加文件即可。这套姿势的招写 `anim_moves_<名>.py` |
| `SourceArt/rooms/room_ch<n>_*.json` | 房间。新字段：物件的 `"cover": 几下打坏`（0 = 打不坏）；`markers.points`：`{"id", "order", "at", "yaw", "r"}` | 地图在 `/Game/Hata/Maps/Ch<n>/L_ch<n>_<名>`；没有地图时，流程用一块空地顶替，并在日志里写明 |
| `Tests/Data/chapter<n>/` | 还没有真文件的一章用的占位数据，目录同 `Content/Data`，**不进游戏包**；第二章的已经删掉 | 真文件进 `Content/Data` 以后，这里同名的**整个文件**自动不算。真文件第一次提交时先照抄占位文件，再一个一个改：只写了一个敌人的真文件会让其余的从 `-HataExtraData` 的游戏里消失，编队随之载入失败。全都有了真的，再删。第三章的五个文件已全部照抄进 `Content/Data`，从那里往下改 |

**房间记录** `run_log.jsonl`：在存档旁边，每间房一行，只在本机。字段见 `RunLog.h`：章、第几局、第几层、房间、编队、险、打／说／选／走／载入各用几秒、掉了多少血、怎么离开、死于谁。`Config/DefaultGame.ini` 的 `[/Script/Hatanashi.HataSession] bRunLog=False` 关掉它。自动测试写自己的一份，不会混进真人的记录。

**还没有地图的一章**：数据先于地图写好。一章的房间只要还有一间没有地图，发行版就不读它的 `run/chapter<n>.json`，后面各章和这一章身份的恩赐也一起不读，玩家打完上一章不会走进空地；`validate_rooms.py` 只报 `WAIT`。只要有了一间，就必须间间都有。编辑器里照常能走，`-HataFinishedOnly` 看发行版的样子。

**程序参数**：`-HataAutoplay=<ch2|ch3|ch4|ch5>` 从「前面各章都已通关」的存档走完整章；没有这一章的内容时，打印一行 `HATA_AUTOPLAY FAIL ch2: there is no content for chapter 2 yet…` 后退出。`-HataAutoplayWants=<房间 id 的一段，或 risk>`：有这样的门就走，不挑最轻松的，用来走到平时不去的房间、波次和险。`-HataAutoplayBell=<stop|let>`：在守钟的房间里拦下那个人，或者放他去敲；不写就按种子轮着来。`-HataFlowCheck -HataSaveSlot=check` 走一遍只有真人才会碰到的事，不要窗口也行；再加 `-HataFlowCheckLater` 只走第二章起的那一半，`-HataFlowCheckThird` 只走第三章的那一段，`-HataFlowCheckPictures` 每过一步存一张图。`-HataFlowCheckFps=20` 或 `144` 换一种帧数再走一遍：有的毛病只在一帧没有步、或者一帧好几步时才有。`-HataExtraData=<目录>` 再读一个数据目录（发行版里没有这个参数）；从渡口打到玄斋倒下：

```
-HataAutoplay=ch2 -HataAutoplayFast -HataSeed=1
```

### 11.3 写一种新敌人

只写数据，三步。

**一、`Content/Data/enemies/chapter<n>.json`。** 例子是焙烙手；三个例子都在 `Content/Data/enemies/chapter2.json`。

```json
{"enemies": [{
  "id": "enemy_bomber", "displayName": "焙烙手", "archetype": "bomber",
  "counterHint": "罐子落地，还要烧一会儿才炸。别只顾着躲，把他们自己人引进圈里。",
  "threatCost": 3, "ground": "cover", "preferredRange": 7, "aggression": 0.6, "thinkInterval": 12,
  "maxHealth": 40, "maxPosture": 60, "moveSpeed": 3.8, "radius": 0.35, "turnDegreesPerSecond": 300,
  "postureRegenPerSecond": 10, "parryWindow": 0, "staggerTicks": 26, "brokenTicks": 120,
  "tuning": {"throw_from": 6, "throw_to": 9, "drop_within": 3},
  "moves": [
    {"id": "move_bomber_throw", "startup": 40, "tracking": 30, "active": 2, "recovery": 50, "range": 9, "arcDegrees": 20,
     "damage": 20, "postureDamage": 40, "hitstop": 8, "telegraph": "unparryable", "harmsAll": true,
     "blast": {"radius": 2.3, "flight": 20, "fuse": 45, "kick": 5}},
    {"id": "move_bomber_drop", "startup": 30, "active": 2, "recovery": 6, "range": 1.2, "arcDegrees": 360,
     "damage": 20, "postureDamage": 40, "hitstop": 8, "telegraph": "unparryable", "harmsAll": true,
     "blast": {"radius": 2.3, "flight": 0, "fuse": 45, "kick": 5}}]
}]}
```

- 单位：时间是刻（60 刻一秒，整数），距离是米，角度是度，回复按每秒。
- 身体的字段名就是 `FighterDef` 的成员名，招式的就是 `MoveDef` 的成员名，不写就取头文件里的默认值。例外：敌人和 Boss 的 `parryWindow` 不写算 0。**写错的名字一律拒绝载入**，不论写在身体、招式、阶段还是 `blast` 里。
- `lunge` 小于 0 = 往后跳（最多 −6 米），只许写在谁也不伤、不按、不推的招里：伤人的招往后走，没有人读得懂。
- 不伤人的招（装填、立定）要写明 `"damage": 0, "postureDamage": 0`：默认值是 10 和 10。能按住、拖慢、推人、炸开的（`hold` `slow` `push` `blast`），两个伤害都写 0 也算会伤人，预警照样要够。
- `DESIGN.md` 的表里没给的数由写这个敌人的包自己定，写进数据；顿帧照第一章：轻的 4，普通 5–6，重的 8–12。
- `EnemyDef` 的字段：`displayName`、`counterHint`、`archetype` 必写；`preferredRange` 0.5–100，`aggression` 0.01–1，`thinkInterval` 1–600，`threatCost` 1–100；`ground`（可不写）是他要的地形：冲的 `lane`，用铁炮和焙烙的 `cover`，会藏的 `hide`，房间的 `ground` 里没有，就不许编进它的 `groups`。`counterHint` 出现在死亡画面上：他怎么伤人，怎么破。
- `telegraph`：`none` `normal` `heavy` `unparryable` `undodgeable` `charge` `projectile`。会伤人的招不能是 `none`；`normal` 和 `projectile` 起手至少 18 刻，其他至少 30 刻；`tracking` 至少在命中前 10 刻结束；`projectileSpeed` 与 `projectile` 必须同时有或同时没有；例外是落成射道的招（玄斋的齐射）：写 `"lane": true`，不写弹速，起手至少 30 刻，自己不打人，由脑用 `AddHazard` 放射道。至少有一招会伤人。
- `blast` 的招：`damage`、`postureDamage` 是爆炸的，`range` 是最远扔多远，`kick` 是轻击或突刺能把它踢出几米，0 = 踢不动。预警必须是 `unparryable`，`flight` 加 `fuse` 至少 30 刻。
- `counter`（架住会返还）要写 `state`：起架那一刻的 `mechanicState`，也就是它的声音，例如 `"counter": {"from": 30, "health": 20, "posture": 30, "halfAngle": 45, "state": "genkei_brace"}`，并要 `"canBrace": true`。这个状态由 `ThinkEnemy`、`ThinkBoss` 在起架的那一刻写上、收架时清掉，所以每次起架都响，脑不用管。这一刻起不了架（收招、硬直、顿帧里），`Brace` 不会提交，也不留在缓冲里：等到能起的那一刻再交。声音表里没有这个状态，要到 `check_audio.py` 才查得出来。
- `tuning`：只属于这个脑的数字。脑没有列出的名字，载入时拒绝。
- `archetype` 决定用哪个脑、要哪些招和哪些 `tuning`。能用的：

| `archetype` | 必须有的招 | `tuning`（都可以不写） |
|---|---|---|
| `swarmer`、`spear_wall` | 任意一招近身的 | — |
| `charger` | 任意一招 `charge` | — |
| `archer` | 任意一招 `projectile` | — |
| `shield_bearer` | `move_shield_press` `move_shield_jab` `move_shield_plant` | `press_every` `plant_every` |
| `musketeer` | `move_musketeer_shot` `move_musketeer_reload` `move_musketeer_butt` | `aim_ticks` `aim_turn` `fires_within` `fires_at_swing_within` `partner_gap` |
| `bomber` | `move_bomber_throw` `move_bomber_drop` | `throw_from` `throw_to` `drop_within` |

其余原型（`monk` `drummer` `attendant` `ally_hold` `ally_shield`）名字已留，载入时说「has no behaviour yet」。要先能载入：在自己的 `EnemyCh<n>.cpp` 里照 `EnemyCh2.cpp` 列一行 `{原型, nullptr, {招}, {tuning}}`，在 `AiShared.h` 声明，在 `Ai.cpp` 的 `BrainOf` 里接上。`nullptr` 表示脑还没写：他站着不动。

**写一个脑**（在自己的 `EnemyCh<n>.cpp` 里，工具都在 `AiShared.h`）

- **每刻都叫。** `ThinkEnemy` 每刻叫一次，死了、被打着也叫。第一行永远是 `Attend`：它看清局面，把名额和记忆里人人都一样的那部分做完，回一个 `Moment`。只有 `Free` 能开始新动作；`Swinging` 时可以改 `mechanicState`，跟踪期里可以转身；别的一律返回 `{}`。
- **记忆** 只有 `BrainMemory`，没有静态变量，没有别处的状态。`step`、`count`、`timer`、`other`、`thing` 各存什么，写在文件开头。`step` 为 0 = 没有占着名额的打算，`Attend` 会把名额还掉；硬直和破防会清掉 `step` 和 `mechanicState`，`count` 不清，自己想清楚被打断以后从哪儿接。
- **什么时候想。** 想出手，问 `WantsTurn`：每 `thinkInterval` 刻掷一次，过了 `timer`、中了 `aggression` 才是真。走位每刻都可以改。随机只用传进来的 `rng`，不看时钟；`rng` 只在 `Free` 里用，掷的次数不要跟画面有关。
- **名额。** 出手只走 `TakeTurn(m, 招)`：它按整串算，占一个，登记每一下落在哪一刻。回 `false` 就是现在不行（人满了、已有捕手、不可挡和不可闪会挨在一起），走位，下回再问。出手前就让人紧张的（端枪、跨步逼近）也要占：`step` 不为 0，每刻 `HoldTurn(m)`，回 `false` 就放弃。不要直接叫 `tokens.TryAcquire`：它不知道他是谁，两名捕手会一起占着名额。原型是 `ambusher` 的另有自己的一个名额（`TurnKind::Ambusher`）：别人占满了他也拿得到，可是同时只有一名，合起来不超过 4 个。不占名额的攻击没有这回事。
- **连招。** `next` 写在数据里。`Struck` 时问 `NextInString(*m.me)`，不是 `nullptr` 就在这一刻提交，不会有空隙；中途不还名额。没有 `next` 的，核心不会从收招里直接接下一刀（`cancelFrom` 这时只管闪避）；要合拍子的（朔望、最后两名剑客），自己在 `beat.On(now + 1 + startup)` 那一刻叫 `EndSwing(world, self)` 截断收招，同一刻提交下一招。
- **Boss 的脑没有 `Attend`**，拿不到 `EnemyDef` 和名额，它做的事要自己做：`me` 为空或不 `Alive`，清掉 `mechanicState`，返回 `{}`；对手问 `LivingFoe`，没有就 `Stand`；起手里 `StillTracking` 才转身；连招问 `NextInString`；`Phase::Idle` 而且 `hitstop` 为 0 才开始新动作。
- **Boss 的记忆没人替他清。** 硬直、破防以后，`mechanicState`、`step`、`timer` 都还是老样子，自己收拾。换阶段只把 `step` 归零，`nextThink`、`timer`、`count`、`beat`、`thing`、`mechanicState` 全留着：看到 `step == 0` 就重设一遍，再把 `step` 改掉。
- **Boss 没有名额**，出不可挡、不可闪之前自己问 `Clashes(world, me, 招)`，整串一起算；这一串要放慢，就问 `Clashes(world, me, 招, 1.25f)`。帮手也看得见他：两下之间的空隙里，下一下照样算。同一刻里 Boss 和帮手同时起手，彼此看不见；玩家的顿帧也能把一下推迟几刻。所以 30 刻是「正常情况」，不要靠它卡得刚刚好。
- **状态带声音。** 画面和声音只认 `mechanicState`，在变的那一刻响。值写成字面量，写进文件开头和 `audio_events.json`（11.4）。凡是玩家要听着应对的，在能应对的第一刻就变。
- **站位。** `Prowl` 守着 `preferredRange` 绕圈，和同伴岔开；`SideSpot` 给侧面或背后的一点；`Walk` 自带的方向再加 `Separation`，不会叠在一起。
- **让同伴。** 扫一遍 `world.Fighters()` 找同队的人，配对的 id 存 `other`，每刻重查他还 `Alive`。自己的枪线上有同伴，不开枪；约好轮流的，用 `BeatClock`：`beat.On(now + 1 + startup)` 那一刻提交，命中就在拍上，不会越走越偏。
- **公平的预警** 有四条：起手够长（载入时查）；方向在命中前至少 10 刻锁死（同上）；第 0 刻就看得见、听得见，画面外的也听得见；同一刻只要求一种回答。所以：不在 `tracking` 之后转身，不靠 `slow` 小于 1 抢快，不因为玩家按了什么就在 18 刻以内还手，骗招（端着等）要有一个说得清的触发条件。

例子：铁炮足轻的骨架，能编译，照占位数据打过；写完的在 `EnemyCh2.cpp`，三个脑都可以照着看。骨架里没写的：装填被打断退回这一声的开头、贴近时用枪托、枪线上有同伴、两人错开 `partner_gap`、放空枪以后退开。

```cpp
// step：0 走位，1 端枪。count：1 = 这一发打完了，要装。timer：端枪时最迟哪一刻击发，平时最早哪一刻再端。
Command ThinkMusketeer(const EnemyDef& def, BrainMemory& memory, CombatWorld& world, FighterId self, FighterId target, AttackTokens& tokens, Rng& rng) {
    Mind m = Attend(def, memory, world, self, target, tokens, rng);
    const MoveDef &shot = def.fighter.moves[0], &load = def.fighter.moves[1];
    if (m.moment == Moment::Swinging && m.me->phase == Phase::Startup && CurrentMove(*m.me)->id == load.id) {      // 三声，一声一个状态
        const Tick at = 3 * m.me->phaseTick / load.startup;
        memory.mechanicState = at == 0 ? "musketeer_load_1" : at == 1 ? "musketeer_load_2" : "musketeer_load_3";
    }
    if (m.moment != Moment::Free) return {};
    if (memory.count == 1) { memory.count = memory.step = 0; memory.timer = m.now + load.startup; return {CommandKind::Attack, m.me->facing, load.id}; }
    if (memory.step == 1) {
        if (!HoldTurn(m)) { memory.step = 0; memory.mechanicState.clear(); return Stand(*m.me); }      // 端着也占名额，每刻续
        const bool lured = m.foe->phase == Phase::Startup && m.distance < Tuned(def.tuning, "fires_at_swing_within", 12), near = m.distance < Tuned(def.tuning, "fires_within", 6);
        if ((lured || near || m.now >= memory.timer) && TakeTurn(m, shot)) {
            memory.count = 1;
            memory.mechanicState = "musketeer_locked";                       // 从这一刻起线不动，20 刻后才响
            return {CommandKind::Attack, m.me->facing, shot.id};
        }
        return Face(TurnTowards(m.me->facing, m.toward, Tuned(def.tuning, "aim_turn", 60) / kTicksPerSecond));
    }
    if (WantsTurn(m) && m.distance < shot.range * 0.85f && HoldTurn(m)) {
        memory.step = 1;
        memory.timer = m.now + ToTicks(Tuned(def.tuning, "aim_ticks", 300));
        memory.mechanicState = "musketeer_aim";
        return Face(m.me->facing);
    }
    return Prowl(m, 1.5f, 0.5f);
}
```

**二、`Content/Data/bodies/chapter<n>.json`。** 没有自己的模型和动作时，借现有的：

```json
{"id": "bomber", "style": "peasant", "mesh": "SK_charcoal",
 "clips": {"move_bomber_throw": "player_sickle_heavy", "move_bomber_drop": "player_sickle_2"}}
```

- `id` 不带 `enemy_`、`boss_`、`npc_`。`style` 是一套姿势；新姿势先在 `styles` 里写 `{"id": "gun", "base": "spear", "strike": "spear_wall_thrust"}`，没有自己的剪辑就用 `base` 的。
- `mesh` 只在 `SK_<id>` 还不存在时用，`clips` 只在 `<招式 id 去掉 move_>` 这段剪辑还不存在时用，所以美术交件以后不用改表，把多余的行删掉就行。`DESIGN.md` 7.3 的剪辑名照用，不改成招式名：交件时在 `clips` 里把招指过去，例如 `"move_bomber_throw": "pot_throw"`。跟着 `mechanicState` 放的剪辑见 11.4。`props` 对武器做同样的事。
- 新的说话人也在这里：`{"id": "messenger", "names": ["传令兵"], "style": "hub", "pose": "stand", "mesh": "SK_ashigaru_swarmer"}`，`pose` 是 `kneel` `stand` `slouch` `squat` 之一，或者一段自己的剪辑的名字；说话时放 `<pose>_talk`，没有就还用 `pose`。只在某一间房里换一个样子：`"rooms": {"room_ch2_sugino": "torch_held"}`。
- 同一个敌人在某几间房里换一具身体：另写一行，加 `"insteadOf": "ashigaru_swarmer", "inRooms": ["room_ch3_nameless_mound"]`（要换掉的那一行的 `id`，和哪几间房）。规则里他还是原来那个人，数据、招式、死亡画面都不变。`HataBodies::LookIn(id, 房间)` 说该用哪一行，引擎造身体时问它。这一行写了 `names`，这几间房里他就叫那个名字（`赤甲兵`）。只有一间房里头一个这样的人是另一个人：`"first": {"room_ch4_name_tent": "red_ladle"}`（木勺别在腰上的那个，绣旗的婆婆说起他）；从哪个标记立起就不再有他，写在旁边：`"unless": "flag_ch4_red_names"`（`HataBodies::FirstIn`）。
- **刀在鞘里、手里拿着东西**：`"states": {"calm": "hub_stand"}` 和 `"sheaths": [[x, y, z, qx, qy, qz, qw], …]` 一起写，说的是他不打的时候怎么站、刀插在哪儿（`SM_Katana_A` 在 `pelvis` 上的位置，厘米和四元数，一把一行）。引擎叫 `AHataArena::Calm(要不要, 连不连 Boss)`：手里的刀藏起来，鞘里的露出来；有一个人没有写，就谁也不收，所以前两章的 Boss 照旧拿着刀说话。`"carries": [{"mesh": "SM_BannerRolled_A", "at": [前, 右, 上], "turn": [俯仰, 偏航, 翻滚], "size": [1, 1, 1], "lumens": 260, "lightAt": [0, 0, -0.32]}]` 是一直带着、哪段剪辑也不管的东西（米和度，从两脚当中的地面量起；`lumens` 不写就不发光；写了 `"bone": "pelvis"` 就挂在这根骨头上跟着动，位置照旧从地面量，按绑定姿势折算；写了 `"cloth": "/Game/….MI_…"` 就换掉材质名带 `Cloth` 的那几格：绯垣膝上那面卷着的旗是赤的）。再写 `"givenOn": "line_…"`，说完这一句，那件东西就到了左吉手里（`UHataFlow::TakeGifts`，跳过的也算）：他有拿着这件东西的姿势，就真的攥在手里（`UHataFighterVisual::Holds`，现在只有白旗，`talk_banner`）；没有就照样挂在他身上，拿法一样。
- **左吉不写这两样**，他自己来：`UHataFighterVisual::Rests(要不要, 马上)` 收刀、拔刀，`Kneels(要不要, 马上)` 跪到人身边、把刀放在右手边的地上，`AtRest()` 问刀收好了没有。`UHataFlow::Tick` 每帧叫 `Rests`：在据点、在说话、在写字、在晋升、或者场子 `IsCalm()` 的时候刀在鞘里；换地图的路上不改，黑下来以前他不会忽然拔刀。黑屏底下和切镜头的地方写「马上」。`AHataArena::Calm` 照旧叫所有人，叫到他就是这一套。挨打或者出手，刀当刻就在手里；只是血变少（读档）不算。动作见 `ART.md` 第 6 节。
- **剧情留在据点的东西**：文件顶上的 `"things": [{"flag": "flag_ch3_persimmon_offered", "place": "hub", "mesh": "/Game/…", "material": "/Game/…", "at": [x, y, 离地多高], "size": […]}]`。那个旗立了，回到据点就看得见，不用改地图（`UHataFlow::PutThings`）。
- 剪辑和招式要一样长：`validate_data.py` 拿 `SourceArt/anim/clips.json` 里每一段的起手、有效、全长和前冲去比它的招，不同就是错误。改了招的刻数或 `lunge`，跟着重跑 `anim_build.py` 和 `import_anim.py`（`-HataAnim=measure` 再量一遍刀尖和脚，也量破防、受击时每个状态演的是哪一段，和起手被截短时手里的东西一刻挪多远）。

**三、放进房间**：`run/chapter<n>.json` 里房间的 `groups`（手写编队，每组费用不超过 `threatBudget`）或 `enemies`（按预算随机抽），二选一。

**检查**：

```
sh Tests/run.sh                                                    # 先编一次
./out/tests/test_ch2_files <文件.json>                              # 只载入这个文件里的敌人和 Boss，逐个说好坏
python3 Tools/QA/validate_design.py                                 # DESIGN.md 里的数和数据一样不一样；改了数就跑
python3 Tools/QA/validate_data.py [--extra <占位数据目录>]            # id、身体、剪辑、编队、flag
```

**声音**：真文件进 `Content/Data` 的那次提交，自己在 `SourceAudio/audio_events.json` 的 `bodyMaterial` 给每个新身体加一行（布 `HitCloth`、甲 `HitArmour`），再跑 `python3 Tools/Audio/build_audio.py --map`；少了它 `check_audio.py` 不过。

**新 Boss** 同理：`bosses/chapter<n>.json`，`counterHint` 必写（死亡画面上的一句），每一招要 `role`（见 `BossRole`；只归某个机制用的写 `special`），每一阶段写 `mechanic`、`healthBelow`、`tempo`、`moves`，至少一招 `strike`。`tempo` 只缩短两招之间的停顿，**不改招式的刻数**；要让新招第一次出得慢（设计里的 ×1.25），脑在 `Command::slow` 里写 1.25，起手和跟踪一起变长；一串里的每一招都写同一个数，别人按它推算下一下。机制名必须已登记：在自己的 `Boss<名>.cpp` 里列 `MechanicDef`（要哪些职责、哪些招、哪些 `tuning`），在 `AiShared.h` 声明，在 `Boss.cpp` 的 `Mechanics()` 接上。`think` 为 `nullptr` 时由通用的脑出 `strike`。换阶段由 `ThinkBoss` 先做好：脑在新阶段的第一刻看到 `step == 0`。

**几个身体的 Boss** 写 `members`（2 至 4 个）。成员 = Boss 自己的数据，盖上成员写出来的字段；`moves` 是加上去的，不是换掉。`beside`：离标记几米，先是朝前，再是朝左。

```json
"members": [{"id": "boss_saku", "displayName": "朔", "beside": [0, -1.5], "moves": [{"id": "move_saku_grasp", "role": "special", "startup": 40}]},
            {"id": "boss_nozomi", "displayName": "望", "beside": [0, 1.5]}]
```

- 血、架势、破防时长是 Boss 的，成员里写了就拒绝；`downTicks` 也不能有。阶段里可以写任何一个成员的招；谁有这一招，由脑看 `FindMove`、`RolesOf`。
- 一条血条：打谁都扣同一条，架势回复按一个人算，破防一起、同样长，血空一起倒。`ThinkBoss` 在第一个身体那里结账，脑只看见结好的数。所有身体合占一个名额。
- 有人在某一段的头一刻退场（望），写在数据里：成员的 `leavesIn`、`leaveState`（12.2），`ThinkBoss` 照办：他躺下，剩下的人接着用剩下的血。只有在别的时刻走的，才由他自己的脑叫一次 `LeaveFight`。
- 每个身体有自己的 `BrainMemory`。要合着拍子的，从同一刻起算同一个 `BeatClock`；要知道对方在干什么，看世界。

### 11.4 冻结的名字

`DESIGN.md` 里所有 id 此后不改名。第二章用到、又不在它的表里的：

- **姿势**：`gun`（铁炮足轻、玄斋）、`bundle`（竹束手）。焙烙手用 `peasant`。
- **武器和物件的网格**：`SM_Teppo_A` 铁炮、`SM_Tanzutsu_A` 短铳、`SM_Ozutsu_A` 大筒、`SM_Ramrod_A` 通条、`SM_BambooBundle_A` 竹束、`SM_FirePot_A` 焙烙玉。都已经是真的网格（`SourceArt/scripts/assets_guns.py`）；`bodies/<章>.json` 的 `props` 只给以后还没有网格的武器用。
- **身体**：`shield_bearer` `musketeer` `bomber` `gensai`；人物 `toothless` 豁牙、`lean_soldier` 瘦子、`messenger` 传令兵、`saltpeter_maker` 硝土匠、`sugino_headman` 杉野名主、`sugino_villager` 村人；群众 `kneeler` 跪着的、`sentry` 看守、`captive` 绑着的，各有第二个人 `_b`，相邻的两个不要用同一个。
- **`mechanicState`**（动画、效果、声音照这个接）：
  - 铁炮 `musketeer_aim` 端着跟人；`musketeer_locked` 线已锁死；`musketeer_load_1` `_2` `_3` 倒药、塞弹、挂火。
  - 焙烙 `bomber_toss` 掂罐子找空地。竹束 `bundle_plant` 立定。
  - 玄斋 `gensai_ignite` 射道亮起；`gensai_volley` 齐射；`gensai_count` 三声装填；`gensai_runner` 叫出冲阵的人；`gensai_load` 给大筒装药；`gensai_white` 火绳发白，这时打；`gensai_misfire` 打偏；`gensai_fire` 打出。白以前挨了打，`gensai_load` 直接到 `gensai_fire`，中间没有 `gensai_white`，`action.startup` 当场改短：剪辑和引信的画面要照 `action.startup` 走，不能照数据里的 112。
    `gensai_empty` 哑火的那一拍，朝台上望 60 刻；`gensai_pot` 三段隔着石垛自己扔罐子，从出手起 40 刻。`BossGensai.cpp` 不报这两个名字，规则里没有东西靠它们：`UHataFighterVisual::SeenState` 从 `hata::GunRows` 和场上的罐子看出来，只给画面用，声音和特效收不到。
  - 剪辑：`musketeer_aim`、`musketeer_locked` → `gun_aim`；`musketeer_load_1` 至 `_3` → `gun_reload_1` 至 `_3`；`bomber_toss` → `pot_toss_idle`；`bundle_plant` → `bundle_plant`；`gensai_ignite` → `gensai_fan`；`gensai_count` → `gensai_count`；`gensai_misfire` → `gensai_misfire`；`gensai_empty`、`gensai_pot` → 同名。其余状态没有自己的剪辑，画面跟招式走。人在破防时，只有 `gensai_misfire` 和 `last_words` 换得掉他的 `<姿势>_broken`，别的状态照设，画面不理。空着手时，剪辑从状态开始的那一刻算起，中途接上的不从头演。
  - 上面这些在 `SourceAudio/audio_events.json` 里都有声音了。`musketeer_locked` `gensai_ignite` `gensai_volley` `gensai_count` 写着 `from`：声音由枪、射道、报数那几行播放，不由状态播放，脑只管照样设状态。射道的 `cause` 要以排号 1–3 结尾（如 `gensai_row_2`），报数才分得出三排。**别的新值**由写脑的包自己加一行（`play` 或写明理由的 `silent`），再跑 `python3 Tools/Audio/build_audio.py --map`；`check_audio.py` 两头对账。它从源码里找字符串，所以状态要写成字面量（`? :` 两边都是字面量也行），不要拼出来。
- **玄斋的机制**：`volley_count` `volley_rows` `cannon_misfire`。
- **`Point` 标记的用途**：`lane`（`Order` 2n 与 2n+1 是第 n 条射道的两端）`rack` `stake` `keg` `bell` `door` `banner` `stand` `boat` `stack`（报信时一处处点着的柴垛）。`Cover` 标记的 `Order` 是几下打坏，0 = 打不坏。
- **目标**：`stand_guard` `warn` `bell` `seize` `rearguard` `settle`。**险**：`risk_three` `risk_second_wave` `risk_veteran`。**地形**：`lane` `cover` `hide`。

### 11.5 文件归属（第二章）

| 包 | 独占 |
|---|---|
| W1 战斗规则 | `Combat.h`、`Combat.cpp`、`CombatShared.h`、`Props.cpp`、`Hazard.cpp`、`DefenceAim.cpp`、`Banner.cpp`、`Orders.cpp`、`Content/Data/combat/`、`test_combat.cpp`、`test_combat_determinism.cpp`、`test_combat_pressure.cpp`、`test_combat_rules.cpp`、`test_combat_things.cpp`、`test_combat_crowd.cpp` |
| W1b AI 底座 | `Ai.h`、`Ai.cpp`、`AiShared.h`、`AiLoadShared.h`、`Enemy.cpp`、`Boss.cpp`、`EnemyLoad.cpp`、`BossLoad.cpp`、`CombatLoad.cpp`、`EnemyAllies.cpp`、`test_combat_load.cpp`、现有 `test_ai*.cpp`、`test_ch2_interfaces.cpp` |
| W2 跑局与目标 | `Run.h`、`Run*.cpp`（`RunLog` 也在内）、`Save.cpp`、`PlayClock.cpp`、`Encounter.*`、`Content/Data/run/chapter*.json` 与 `doors.json`、`test_run*`（`test_run_boons.cpp` 除外，归 W5） |
| W3a 第二章敌人 | `EnemyCh2.cpp`、`Content/Data/enemies/chapter2.json`、`test_ai_ch2.cpp`、`BotsCh2.h` |
| W4a 玄斋 | `BossGensai.cpp`、`Content/Data/bosses/chapter2.json`、自己的测试 |
| W5 恩赐 | `Boons.h`、`CombatBoons*.cpp`、`Content/Data/run/boons_*.json`、`test_combat_boon*`、`test_run_boons.cpp` |
| W6 人物与武器 | `SourceArt/scripts/character_*.py`、`build_character.py`、`assets_props.py`、`assets_guns.py`、`Docs/ART.md` |
| W7 动画 | `SourceArt/anim/`、`SourceArt/scripts/anim_*.py`、`HataAnim*`、`HataFighterVisual*`、`HataBodies.*`、`Content/Data/bodies/` |
| W8a 构件 | `room_kit_lime.py`、`kits/lime.json`、`kits/lime.materials.json` 与自己的 `fbx`、贴图 |
| W9a 房间数据 | `SourceArt/rooms/room_ch2_*.json` |
| W10 存图（只有一人） | `Content/Hata/Maps/**`、`build_rooms.py`、`room_plan.py`、`shared.json`、`validate_rooms.py`、`HataRoom*` |
| W11 引擎流程 | `HataFlow*`、`HataSession*`、`HataArena*`、`HataFighter.*`、`HataCharacter*`、`HataData.*` |
| W12 界面 | `HataUi*`、`HataScreens*`、`SourceUi/` |
| W13 声音与效果 | `HataFx*`、`HataFeedback*`、`SourceAudio/`、`Tools/Audio/`、`Content/Data/audio/` |
| W14 剧情 | `Narrative*`、`Content/Data/narrative/`、`test_narrative*`、`Docs/STORY.md` |
| W15 验收 | `Bots.h`、`Chapter.h`、`Room.h`、`Shipped.h`、`test_chapter.cpp`、`test_engine_loop.cpp`、`test_pacing.cpp`、`replay_hashes.cpp`、`HataAutoplay*`、`Docs/QA.md` |
| 集成者 | `Types.h`、`Json.h`、`HataMarker`、`HataUnits`、`import_assets.py`、`LICENSES/`、`Docs/ARCHITECTURE.md`、`Tests/Data/`、`Tools/QA/validate_data.py`、`Tools/QA/validate_design.py`、`Tools/QA/compare_replays.py` |

表里没有的文件归集成者。`bodies/` 归 W7，`audio_events.json` 归 W13，但每个包可以在里面加自己的行：自己的人、自己的 `mechanicState`、自己的 `bodyMaterial`，一样一行；`Content/Data/audio/events.json` 是生成的，冲突时重跑 `build_audio.py --map`。改了 `HataCore` 的包都要跑 `python3 Tools/QA/compare_replays.py <改之前的提交> --seeds 200`：第一章的六种回放逐刻相同才算没碰到第一章。

`SourceArt` 上限 1400 MB（第三章的人并入时从 1000 放宽）；新人物的贴图至多 1K，由 `validate_art.py` 检查（`ART.md` 有说明）。

---

## 12. 第六轮：第三章的接口（W0）

设计在 `DESIGN.md` 2.4、2.8、3、4.2、5.2、5.6、5.7、6、7；这里只写名字、接口、文件和归属。第 11 节照旧有效，写法也相同：注释里的 `[W2]` 这类标记 = 已声明、会读入和检查，**还没有作用**，由方括号里的包填，填好就删掉标记。数字以 `DESIGN.md` 的表为准，表和数据由 `validate_design.py` 对。

**包**：敌人 W3b，朔望 W4b，恩赐 W5，跑局与目标 W2，剧情 W14，城下构件 W8b，天守构件 W8d，人物与武器 W6，动画 W7，引擎流程 W11，界面 W12，声音与效果 W13，房间 W9 / W10，数值 W15。

### 12.1 冻结的名字

此后不改名。要加新的，写进自己的报告。

**敌人**（`Content/Data/enemies/chapter3.json`，原型名同前）

| id | 身体 / 姿势 | 招 | `tuning`（都可以不写） |
|---|---|---|---|
| `enemy_duelist` 城下剑客 | `duelist` / `katana` | `move_duelist_cut_1` 接 `_2` 接 `_3`，`move_duelist_held`，`move_duelist_riposte` | `held_share` `guard_share` `waits_at` `pair_beat`（最后两名轮流出刀，隔几刻，45） |
| `enemy_ambusher` 乱波 | `ambusher` / `peasant` | `move_ambusher_leap`，`move_ambusher_low_cut`，`move_ambusher_vanish` | `behind_degrees` `leap_from` `leap_to` `seen_ticks` `gone_ticks` |
| `enemy_grappler` 捕手 | `grappler` / `spear` | `move_grappler_hook`，`move_grappler_rope`，`move_grappler_shove` | `rope_from` `rope_every` `side_from` `side_to` |

**Boss**（`bosses/chapter3.json`）：`boss_twins`，成员按次序 `boss_saku` 朔（0）、`boss_nozomi` 望（1）。招 `move_twin_cut`、`move_twin_cut_2`（起手 26，只给三段：补刀以后 35 刻就要再落一刀）、`move_twin_cross`、`move_twin_fill`、`move_twin_water`，朔另有 `move_saku_grasp`。机制 `twin_even`、`twin_long_short`、`twin_empty`，一段一个。`tuning`：`beat_short` `beat_long` `beat_even` `rest_ticks` `same_man`（连着弹同一个人时架势乘几，0.5）`fill_after`（连着打中同一人几下）`gap_from` `gap_to`（两人与玩家的夹角）`empty_cut`（三段空拍里补的那一刀落在第几刻）。血条和死亡画面写 `displayName`，就是「望」。

**`mechanicState`**（动画、效果、声音照这个接；写成字面量；每一个都要在 `SourceAudio/audio_events.json` 有一行）

| 值 | 谁 | 什么时候 | 剪辑 |
|---|---|---|---|
| `duelist_held` | 剑客 | 举刀停住，`move_duelist_held` 第 0 刻起 | `duel_held` |
| `duelist_drop` | 剑客 | 同一招第 40 刻，肩一沉：信号 | 同上 |
| `duelist_caught` | 剑客 | 挡下你连着的第三刀，还手的那一刻；单独一记重击，不管他接住了还是让开了，也一样还 | `duel_riposte` |
| `duelist_waits` | 剑客 | 别的剑客在打，他退到 5 米外看着 | — |
| `duelist_lead` | 剑客 | 只剩两名剑客轮流出刀时，下一刀是他的：先踏半步，袖口更亮，同 `twin_lead`；到这一刀落地为止 | 同招式 |
| `ambusher_hide` | 乱波 | 藏着，等你背对他。同时 `Fighter::unseen` 为真（12.2） | `shadow_crouch` |
| `ambusher_scrape` | 乱波 | 起跳第 0 刻：带方位的擦地声 | `shadow_leap` |
| `ambusher_vanish` | 乱波 | 后跳，退回藏处 | `shadow_vanish` |
| `grappler_level` | 捕手 | 叉端平，跟着你转 | `fork_hook` |
| `grappler_fixed` | 捕手 | 叉尖定住，`move_grappler_hook` 第 24 刻：这时侧闪 | 同上 |
| `grappler_hold` | 捕手 | 叉住了人（`Phase::Held` 的 `heldBy` 是他） | `fork_hold` |
| `grappler_rope` | 捕手 | 甩绳起手 | `fork_rope` |
| `twin_lead` | 朔、望 | 下一刀是他的：先踏半步，袖口更亮；到这一刀落地为止。一、二段在起手那一刻亮，三段提早到落刀前 64 刻（补刀和它后面那一刀例外，`DESIGN.md` 4.2）。连着两刀都是他的，中间空一刻，不然不会再亮、再响 | `twin_ready` |
| `twin_rest` | 朔、望 | 下一刀不是他的：刀横在身前，刀尖压低，袖口暗着 | — |
| `twin_call` | 朔、望 | 二段：喊上半句 | — |
| `twin_answer` | 朔、望 | 二段：接下半句，刀落下的那一刻 | — |
| `twin_both` | 朔、望 | 合斩起手，两人同时；望要是还在收上一刀，收完再跟上，至少在落刀前 34 刻 | `twin_cross` |
| `twin_bell` | 朔、望 | 补位起手第 0 刻：带方位的铃。换成架枪 | `twin_fill` |
| `twin_low` | 朔、望 | 水面扫起手 | `twin_water` |
| `nozomi_falls` | 望 | 走到刀前倒下，此后不在场（`LeaveFight`） | `nozomi_fall` |
| `saku_empty` | 朔 | 三段的空拍：从他的刀落下起，到下一次 `twin_lead` 为止（平常 26 刻，要补刀时 14 刻） | — |
| `saku_reaches` | 朔 | `move_saku_grasp` 起手 | `saku_grasp` |
| `last_words` | 朔 | 打完：刀停在半空（引擎设，同玄斋） | `saku_reach` |
| `bell_run`、`bell_ring` | 跑去敲钟的杂兵 | 在跑；敲着 | —、`bell_ring` 没有时用 `<姿势>_idle` |
| `mound_rise`、`mound_settle` | 冢里的六个人 | 从土里或地上站起；把东西挂回桩上，坐下，不再起来 | `old_rise`、`old_settle` |

`bell_run`、`bell_ring`、`mound_rise`、`mound_settle` 都由引擎设，脑不用管（12.3）；`bell_ring` 和 `mound_rise` 只演 60 刻，他一动手就让位。

**剪辑**（7.3，第三章这一批）：`duel_cut_1` `duel_cut_2` `duel_cut_3` `duel_held` `duel_riposte`；`fork_hook` `fork_hold` `fork_rope` `fork_shove`；`shadow_crouch` `shadow_leap` `shadow_low_cut` `shadow_vanish`；`twin_ready` `twin_cut_a` `twin_cut_b` `twin_cross` `twin_fill` `twin_water` `saku_grasp` `saku_reach` `nozomi_fall`；左吉 `held` `held_break` `write_kneel`，说话用的 `talk_sheathe` `talk_draw` `talk_listen` `talk_speak` `talk_kneel` `talk_write` `talk_banner`；群众 `crowd_kneel` `villager_flee`（孩子也用）`alin_write` `alin_write_talk`；冢里的人 `old_kneel` `old_rise` `old_settle`。朔照原样用，望用左右反过来的一份，名字后面加 `_m`（`twin_cut_a_m`）；镜像由 `anim_build.py` 生成，不手工做。

**姿势**：新增三套，每套都有站、走、跑、闪、踉跄、破防、倒地：`dual`（朔、望，双刀）、`fork`（捕手）、`shadow`（乱波）。剑客用 `katana`。

**剪辑和姿势，落地时多出来的**（动画两组合并以后，以 `SourceArt/anim/clips.json` 为准）：

- `duel_ready`、`twin_ready`：「下一刀是我」的那半步，刀在第 11 刻竖起。`duel_cut_1` 自己也以这一下开头，表里的 `sign` 是刀竖起的那一帧；先放过 `_ready` 的，招就从那一帧接着演，不再走第二遍。
- 冢里的三个人拿三样东西，`old_rise`、`old_settle`、`old_kneel` 各有不带尾巴的（刀）、`_spear`、`_bow` 三种。**变体的规矩**：找 `<剪辑>_<姿势>`，有就用，没有用 `<剪辑>`。`old_settle` 在第 148 刻把东西挂上桩，桩在他身前 0.5 米。已经跪在桩前的人用 `old_kneel*`。
- 身体表的行可以写 `"mirror": true`：有 `_m` 的剪辑就用 `_m`，不必在 `clips`、`states` 里逐条指；望用它。武器表里的 `which: 1` 是说左手那把和右手是同一件东西的第二把。
- `clips.json` 的新栏：`loop_to`（从 `loop_from` 演到这里就回头；招带 `hold` 时，抓着人的那段就这样转）、`sign`、`advance`（自己往前走的米数和四个帧）、`grabs`（张开手去抓，写的是哪只手）、`home`（规则提前结束收招时，从这一帧起快放着收回来）、`waits`（最后一句话之前刀悬着的那一段）。`Clip.keen` 只在烘焙时用：刀刃偏开超过 35 度就不许过。
- `HataFighterFork.cpp`：叉杆在捕手手里前后滑，1.5 到 2.6 米之间铁叉都卡在人身上；再近再远会穿或够不着，规则不因此改。
- **招的刻数或距离一改，剪辑要重烘再导入**：`anim_build.py`、`import_anim.py`。不改就由 `validate_data.py` 拦下。

**身体**（`bodies/chapter3.json`，说话人的名字与台词一字不差）

| id | 是谁 | 姿势 |
|---|---|---|
| `duelist` `ambusher` `grappler` `saku` `nozomi` | 上面 | — |
| `alin` 阿铃 | 账所里抄账 | `alin_write` |
| `genkei` 严景 | 朔倒下以后走进院子（`walkUp`）；第五章的 Boss 用同一具 | `stand` |
| `gate_clerk` 门吏 | 城下大道，捧着名册 | `stand` |
| `town_child` 城下的孩子 | 看见他就跑，状态 `flee` | `stand` |
| `lantern_seller` 灯贩 | 宵市里低声问他是哪个村的 | `squat`（守着地上的灯） |
| `kneeler_town` `kneeler_town_b` `kneeler_town_c` | 跪在路边的城下人：男、女、老人。不说话，摆的时候轮着用 | `crowd_kneel` |
| `swarmer_old` `wall_old` `archer_old` | 冢里的人：杂兵、枪列、弓手最旧的样子。规则里仍是 `enemy_ashigaru_swarmer`、`enemy_spear_wall`、`enemy_archer`；三行都写着 `insteadOf` 和 `inRooms`（11.3），进了这间房引擎自己换上 | — |

已有的照旧：`otsune` 阿常（茶屋）、`peddler` 行商（宵市）、`hiiragi` 柊木。剧情还要别人，在 `STORY.md` 的人物表里写名字，自己在 `bodies/chapter3.json` 加一行。

**武器和手里的东西**（支点在主手，+X 朝尖端，+Z 朝上，米）

| 网格 | 总长 | 前端 / 后端 | 握处半径 | 另外 |
|---|---|---|---|---|
| `SM_Sasumata_A` 刺又 | 2.40 | 1.45 / −0.95 | 0.0175（同枪，左手在支点后 0.72） | U 形铁叉，内宽 0.36，深 0.24；叉颈一段逆刺；插座 `Tip` 在叉口正中 |
| `SM_Nawa_A` 捕绳 | 盘径 0.22 | 支点在盘心 | 0.012 | 挂左腰；甩的时候换到左手 |
| `SM_NawaLoop_A` 绳套 | 圈径 0.30 | 支点在绳结 | 0.008 | 飞出去的那一头；中间的绳由效果画，从左手到绳结 |
| `SM_Katana_A` | 已有 | 0.780 / −0.193 | 0.0170 | 剑客一把，朔、望左右手各一把 |
| `SM_Sickle_A` | 已有 | | | 乱波：平时扮成卖菜的，拿的就是镰 |
| `SM_Brush_A` 毛笔 | 0.24 | 0.11 / −0.13 | 0.005 | 阿铃、左吉；笔头另一材质，沾墨 |
| `SM_BannerRolled_A` 卷着的白旗 | 1.30 | 0.85 / −0.45 | 0.016 | 严景递过来的；第四章展开 |
| `SM_Mound_Bowl_A` `_Sickle_A` `_Sandal_A` `_Comb_A` `_Coin_A` `_Flute_A` | ≤0.25 | 支点在挂绳的地方 | — | 破碗、镰刀、草鞋、木梳、铜钱、竹笛：人腰里一件，自己的桩上同样一件 |

**恩赐**（`run/boons_samurai.json`，`minRank` 都是 `samurai`，都写 `"fromChapterId": "ch3"`；流派 `月刃`，赤刃是 `怨火`，后两个是 `地藏`，稀有度见 2.8）。行为名按这个次序加在 `CombatBoons.cpp` 清单的末尾：

| 恩赐 | `behaviour` | 恩赐 | `behaviour` |
|---|---|---|---|
| `boon_clean_edge` 净刃 | `parry_window` | `boon_moon_debt` 借刃 | `parry_debt` |
| `boon_answering_cut` 还刃 | `parry_answer` | `boon_half_moon` 半月 | `parry_break_sweep` |
| `boon_sheath_breath` 纳息 | `parry_stamina` | `boon_red_edge` 赤刃 | `parry_low_health` |
| `boon_moon_pair` 分月 | `parry_two_men` | `boon_thirty_seven` 三十七步 | `steps_ward` |
| `boon_arrow_turn` 回矢 | `parry_turns_arrow` | `boon_unplaned_stake` 未刨之桩 | `first_break_stamina` |
| `boon_still_water` 止水 | `parry_after_stillness` | | |

后两个稀有度 3，只在无名冢；那间房写 `"offersOneOf": ["boon_thirty_seven", "boon_unplaned_stake"]`，三选一里至少有一个（12.2）。

**标记**：剧情 `flag_ch3_hunted` `flag_ch3_met_alin` `flag_ch3_true_ledger` `flag_ch3_found_out` `flag_ch3_mound_son`；代码写的 `flag_ch3_cleared` `flag_ch3_mound_open` `flag_ch3_nameless_mound_found`，外廊的钟一声没响 `flag_ch3_bell_silent`（那间房的 `wellFlag`）；教学 `flag_lesson_parry`。目标 `flag_ch3_goal`。只有台词自己设、自己问的（谁见过谁、重讲、升身份）归 W14，写在 `STORY.md`，这里不列。
**线索**：`clue_ch3_blank_stakes`（`room_ch3_old_field`），`clue_ch3_red_thread`（`room_ch3_red_thread_slope`），`clue_ch3_marching_count`（据点，`hubClues`）。三条都写在 `room_ch3_nameless_mound` 的 `clueFlags`，任意两条开门。

**房间**（17 间；地图 `/Game/Hata/Maps/Ch3/L_ch3_<名>`）和它必须有的标记。所有房间照通用约定（一个起点、三扇门、一个领奖处、六个以上敌人出生点）：

| id | 名 | `ground` | 必须有的 `Point`、`Cover` |
|---|---|---|---|
| `room_ch3_castle_road` | 城下大道 | — | — |
| `room_ch3_dyers_yard` | 染坊晒场 | lane hide | `hide` 0–2（布后） |
| `room_ch3_town_bridge` | 町桥 | lane | — |
| `room_ch3_old_field` | 河合原 | lane cover | `Cover` ≥3，打不坏 |
| `room_ch3_red_thread_slope` | 红线坡 | lane hide | `hide` 0–1（草里） |
| `room_ch3_rice_store` | 米藏 | lane cover | `Cover` ≥3 |
| `room_ch3_night_market` | 宵市 | — | — |
| `room_ch3_duel_crossing` | 辻 | lane | — |
| `room_ch3_store_lane` | 藏间窄巷 | lane hide | `hide` 0–2（檐下、土藏之间） |
| `room_ch3_tea_hut` | 茶屋 | — | — |
| `room_ch3_execution_ground` | 刑场 | lane | — |
| `room_ch3_ledger_outer` | 账所外廊 | cover hide | `bell` 0（钟），`hide` 0–1，`Cover` ≥3（廊柱，打不坏） |
| `room_ch3_ledger_house` | 账所 | — | — |
| `room_ch3_inner_gate` | 中门 | lane cover | `Cover` ≥3 |
| `room_ch3_book_corridor` | 书库长廊 | cover hide | `Cover` ≥3 打不坏的柱，另有册架：`Id` 是 `shelf`，`Order` 3；`hide_shelf` 0–2，各在一座册架后 1 米内 |
| `room_ch3_nameless_mound` | 无名冢 | — | `pace` 0，`stand` 0，`stake` 0–6（12.3） |
| `room_ch3_ledger_court` | 账所中庭 | — | 圈里什么也不放；石灯在圈外 |

- **新的 `Point` 用途三种**：`hide` 藏身处（`Order` 从 0 起，半径 0.6–1.2 米，朝向 = 他往外看的方向）；`hide_shelf` 册架后面的藏身处，别的都一样，只在册架还立着的时候算；`pace` 起步的石头（朝向 = 该走的方向）。乱波的脑问 `ai_detail::HidingPlaces(world)`（`AiShared.h`）：现在还藏得住的地方，一处也没有时他只后跳，不消失。草里、布后、檐下的写 `hide`，一直算；地形 `hide` 有哪一种都行。
- **打得坏的册架**：`Cover` 的 `Id` 写 `shelf`，`Order` 3，`combat/things.json` 已有这一行：好的 `SM_RoomKeepShelf_A`，碎了 `SM_RoomKeepShelfBroken_A`（`SM_RoomKeepShelf_B` 是另一种柜子，不是碎的那一件）。同一个枢轴、同一个占地；房间文件里网格用好的那一件并写 `"cover": 3, "tag": "shelf"`，与第二章的竹束同一套办法。三发箭打得碎，刀也砍得碎：`combat/props_chapter3.json` 里它有 `posture` 90，重击两下。碎了以后，中心在它 1 米内的 `hide_shelf` 不再算藏身处。

**门上、屏上的字**

| 哪儿 | 字 |
|---|---|
| 无名冢的门 | 房间写 `"sign": "三十七步"`：门牌用它，不用房名；下面照旧是「？？？」。进去以后的房名、存档和日志仍是「无名冢」 |
| Boss 房 `healsText` | 先把气喘匀 |
| 晋升 `rankDecisions.hatamoto` | 见 `run/doors.json`；第四章的键 `{plant}` 等旗做好再写进去 |
| 教学条 `flag_lesson_parry` | 刀落下的那一瞬按 `{guard}`：弹开他。要点：弹的是拍子，不是刀（用字归 W12） |

**写字的编号**：`write_ch3_kuzunoha_sakichi`（葛叶左吉，`room_ch3_ledger_house`）、`write_ch3_saku`（朔，`room_ch3_ledger_court` 打完以后）。以后两次：`write_ch5_names`、`write_ch5_last_stroke`。

### 12.2 规则与引擎：现在就能用的，和留着没填的

| 在哪 | 现在就能用 | 已声明，未填 |
|---|---|---|
| `Combat.h` | `CombatHooks::OnGuard(world, self, Tick& window)`：刀刚举起来、窗口还没开始算的那一刻问一次，可以改这一次的窗口（借刃、止水、净刃的上限都从这里走）；太早重按、根本不会弹刀的，不问。`Fighter::parryTicks` 是正在用的窗口。`Action::arcDegrees`：大于 0 时，这一刀扫这么多度，不按招式的；`OnStart` 里设（半月）。`Contact::shot`：是哪一发；`CombatWorld::TurnShot(哪一发, 谁, 几成)`：在 `AfterStep` 里把刚被弹开的箭送回射手，伤害和架势是原来的几成（回矢写 4，对 Boss 写 1）。`Fighter::unseen`：藏着，锁不住、不画血条、不算「看得见的敌人」；打得到。`CombatWorld::SitDown(id)`：停手坐下，`out`，不死不倒（冢里的人）。`KitDef::later`：从哪一章起这个身份的弹刀窗口换成多少；`KitDef::higher`：穿着这一套升了官，血变多少（`KitHealth(kit, rank)`）。`Fighter::sharesWith`、`ShareABar(a, b)`：两个身体是不是共用一条血的同一个 Boss（分月要问：那条架势只加一次）；恩赐看不到 `BossDef`，只能问这个。`PropDef::posture` 也能写在掩体上（11.1）。`MoveDef::lunge` 可以小于 0（11.3） | — |
| `Ai.h` | `BossMember::leavesIn`、`leaveState`：这个身体在第几段的头一刻退场、退场时演什么，`ThinkBoss` 照办（脑换成自己的也一样）；`BossName(def, world)`：血条上现在写谁，空 = 不写了；`BossBody` 照旧。`TurnKind`：乱波自己的那个名额，`TakeTurn`、`HoldTurn` 按原型认（11.3） | — |
| `Run.h` | `promotesTo` 可以不写 = 不再晋升；`RoomDef::sign`；`RoomDef::offersOneOf`：三选一里至少有一个是这里面的，直到他全都拿过；`Offers()` 已经照办，稀有度 3 的只许写在隐藏房里；`RoomDef::alone`：只许写在有编队的精英房，1 至 5，编队开头的这么多人一个倒下再上一个，剩下的一起上，每一组都至少要剩一个人（辻写的是 1）。`boons_samurai.json` 一个恩赐也没有时，载入不查这几个名字，有了就查；`ReachedChapter(content, 章, 从哪一章起)` | — |
| `Encounter.h` | `bell`、`settle` 整个能玩：数据、事件、`Joined`、`Shape`、`Leads`、`Calms`；`Called()`：钟响了叫谁来，`Start` 以后就知道；`ReplacesPlan(kind)` | — |
| `Writing.h` | `StrokeBook`、`LoadStrokes`、`WritingHand`（往哪推、写到哪儿、跳过） | — |
| `Narrative.h` | `LineDef::write`；`LineDef::sound`：这一句开始时响一声，写 `SourceAudio/audio_events.json` 里 `cues` 的名字（12.4）。章的 `story` 多三栏：`turnLine`（从这一句起她转过身来）、`darkLine`（这一句说完灯灭，退出再进也还灭着）、`fleeLines`（说完这几句的人往门口跑） | — |
| `EnemyCh3.cpp`、`BossTwins.cpp` | 三个原型和三个机制都有脑了（W3b、W4b） | 数值 W15 在真房间里量过了（`DESIGN.md` 1.2、4.2、5.2） |
| `HataArena` | 两个身体的 Boss：一条血条、死的先倒、剩下的接着打；锁定的人退场，自动转到还站着的那个；`BossNamed()`、`BossAtTheEnd()`。目标派来的人（`Comes`）、领着走的人（`Leads`，绕墙照旧）、坐下的人（`Settled`）、少一个名额（`Calms`）都接好了，规则在 `Encounter.cpp`。会玩的程序在引擎的空地上两种都打过：奔钟的人拦得下，也能放他绕过去敲响、再来一拨；六个人各自坐在自己的桩边，冢算完。**没有见过的**：坡道和三十七步，还没有带 `pace` 点的地图 | 已接：钟和冢的画面、坡道与数出来的步数、`Opened` 时淡黑换地方、`encounter_settled` 的字放到坐下的那个人头上 |
| `HataScreens`、`HataUiWriting.cpp`、`HataUiInk.*`、`HataUiGoals.*` | `ShowWriting(哪一次, Done)`、`WritingWants(方向)`：纸和布两种页，键盘、摇杆、十字键、按住鼠标拖都行；`HataUiInk` 画笔画和墨，`HataUiGoals` 画钟和冢两种目标。写字和晋升用三个声音：`brush`、`paper`、`thumb`（`audio_events.json` 的 `ui`）。窗口失去焦点时，开着的屏松开所有的键 | — |

**弹刀窗口。** 武士的窗口在第一、二章是 9 刻，从第三章起 11 刻：`player_moves.json` 里武士那一套写 `"later": {"fromChapterId": "ch3", "parryWindow": 11}`，`ApplyKit(身体, 一套, 到了没有, 身份)` 的第三个参数问 `ReachedChapter(content, 这一趟的章, kit.later.fromChapterId)`。程序玩家也照这个调，否则量的是 9 刻。恩赐往上加，合计至多 16，由加的那一方在 `OnGuard` 里截住。

**旗本穿武士的那一套**，血 130 写在 `"higher": [{"rank": "hatamoto", "maxHealth": 130}]`。第三章做的时候没有另开一套，因为那时旗本的招和武士一模一样。**第四章已经分出来了**（13.2）：四套，旗本那一套血 130，旗从第四章起才有，第一至三章打起来照旧和武士一样；`higher` 现在在旗本那一套里，写着大将 140。跟着改的断言在 `test_ai_room.cpp`、`test_combat_load.cpp`、`test_ch3_interfaces.cpp`、`Tools/QA/tests/test_validate_design.py`。

**两个身体的 Boss，谁做什么。**
1. 引擎在 Boss 房的出生点调 `AddBoss`：朔在左、望在右（成员的 `beside`）。`BossStands()` 是还站着的第一个，血条画给它；`BossDef::displayName` 是「望」。
2. 望退场写在数据里：她那个成员 `"leavesIn": 3, "leaveState": "nozomi_falls"`。第三段的头一刻 `ThinkBoss` 替她叫 `LeaveFight`、设 `mechanicState`，W4b 的脑不用管。她从此 `out`，`phase` 是 `Dead`，血照共用的那条算；引擎画她倒下，不算击倒（没有 `Killed`），不给恩赐算数，不停下打斗。
3. 名字消失：血条上的名字问 `BossName`（引擎里 `AHataArena::BossNamed()`）：`displayName` 是谁的，谁退了场就没有名字了。界面约 1.4 秒里淡去它，血条留着。
4. 锁定：锁着的人 `out` 或倒下时，`AHataCharacter::AfterTheLast` 转去这个 Boss 还站着的另一个身体；没有就松开。藏着的人（`Fighter::unseen`）锁不上，锁着他时他一藏也松开。玩家按键换人照旧。
5. 换段的话：`boss_phase`，`phase` 1 是上弦打完，2 是满月打完（望倒下那一刻，全场停着说）。说话人 `朔`、`望` 由 `story.bossSpeakers` 指到身体 0、1。
6. 打完：`last_words` 只给没有退场的身体，望仍旧倒着。打完以后要找「最后和他打的那一个」（镜头、对话站位、死亡提示）的，问 `AHataArena::BossAtTheEnd()`。
7. 死在两人手里：引擎把出刀的那个身体（`boss_saku` 或 `boss_nozomi`）交给 `Die`，死亡屏和房间日志照写他的名字；`lastRun.killedBy` 记的是这一章的 Boss（`boss_twins`），台词的 `killedBy` 只认它，不认身体。提示用 Boss 的 `counterHint`，由 `UHataSession::BossOf` 找到。

### 12.3 守钟和引归：谁叫谁

两种都用同一套新东西：**跟着某个点来的人**。

- `EncounterEvent::Kind::Comes`：`point` 那个点的人来了，`enemies` 里只有他一个。引擎照数据造他，先过 `Director.Shape(def)`（改快慢、改倒下多久），`Add` 以后立刻 `Director.Joined(world, id, point)`。10 秒还没进场就不等他了。他从离**自己那个点**最远、又没有人站着的出生点进来，钟和冢都一样。
- `Director.PointOf(id)`：他归哪个点，没有是 -1。界面用它给人和桩画同一个小图标。
- `Director.Leads(id)`：真 = 这一刻由目标领着，不问他的脑（引擎替他设 `bell_run`）；引擎交 `Director.Lead(world, id)` 给的命令，并且照样替他绕开墙（目的地是 `Points()[PointOf(id)].at`）。

**`bell`**（`room_ch3_ledger_outer`）：`{"kind": "bell", "ticks": 720, "budget": 4, "runner": "enemy_ashigaru_swarmer"}`。`runner` 可以不写 = 费用最低的敌人。
1. `ReplacesPlan(bell)` 是假：编队一开始就站在场上，和普通的一仗一样。
2. 第一步报 `Comes`（点是 `bell`）。他从离钟最远的出生点跑，不打人，不占名额，`mechanicState` 是 `bell_run`。`State().left` 是还有多少刻敲响，`progress` 走了几成；到 720 刻还没到也算到。
3. 他倒下：`Done`，`well` 为真。他到了：先 `Bell`（`who` 是他；引擎给他设 `bell_ring`；问场景 `encounter_bell`），再一个 `Wave`（`budget` 从编队里抽），再 `Done`，`well` 为假。`Done` 以后剩下的人打完，房间才安静。
4. `wellFlag` 说的是**上一次**去的时候：再走进这间房，`RunDirector::Enter` 就把它撤掉，钟没响才重新立。别的目标（全村都敲开）立了就不撤。

**`settle`**（`room_ch3_nameless_mound`）：`{"kind": "settle"}`，数都有默认值，可以改：`need` 6（几个人）、`atOnce` 3、`ticks` 240（躺多久）、`radius` 1.5（离桩几米算到了）、`pace` 0.85（动作和走路的快慢）、`steps` 37、`calm` 3（坐下几个以后名额变 1）。
1. `ReplacesPlan(settle)` 是真：场上先没有人。玩家从 `PlayerStart` 出来，在坡道上。
2. **数步子**：从 `pace` 点朝它的方向走，每 0.65 米一步，报 `Paced`（`count` = 第几步）；偏开 30° 以上、又离那条线 1 米开外（石头的 `radius` 更大就按它；走到石头背后也算），报一次 `Paced`、`count` 0，这以后怎么走都不数，要先回到石头边（同样的距离以内）再从头数；数到一半自己走回石头边，也报一次 0。所以收到 0，画面和声音要把人引回石头。走满报 `Opened`（`point` 是 `stand`；问场景 `encounter_opened`）：引擎淡黑，把玩家放到 `stand`，再亮。**没有 `pace` 点就不数**，一开始就在冢里：空地上就是这样，坡道 24 米，放不下。`stake` 不到 `need` 根，照普通的一仗打。
3. 编队的次序就是桩的次序：第 n 个人归 `stake` n。先来 `atOnce` 个，每坐下一个再来一个。身体用 `swarmer_old`、`wall_old`、`archer_old`，引擎按 `inRooms` 换上；他进场时、每次躺下又站起来时，引擎给他设 `mound_rise`。`Shape` 给他 `downTicks`，`Joined` 把 `undying` 设真：血空了躺 240 刻，以六成血自己站起来，次数不限。
4. 他在自己的桩 `radius` 内硬直、破防或倒下：`Settled`（`point` 是桩，`who` 是他；问场景 `encounter_settled`，坐下几个问几次）。引擎叫 `CombatWorld::SitDown(who)`，状态 `mound_settle`。
5. 坐满 `need` 个：`Done`，`well` 为真。`stake` 6 是第七根，字没有刨掉，没有人归它：打完以后剧情的 `look` 标记在那儿。会玩的程序会把人引到桩边：近身的，它等在桩后，隔着他兵器够得到的那么远；弓手，它绕到远侧去逼。空地上（没有地图时）`bell`、`stand`、`stake`、`hide` 都会摆好，所以这两种目标和乱波的藏身处不等地图就能试。
   **人不出冢**：谁离 `stand` 16 米以外，就不再听自己的脑，沿着能走的路自己回来，走进 12 米再接着打（`AHataArena::KeepsToTheMound`；已经出手的那一招照样打完）。会玩的程序领着人时站在桩后等，不去追最近的那一个。
6. 桩上和腰里的东西按次序：0 破碗、1 镰刀、2 草鞋、3 木梳、4 铜钱、5 竹笛（`SM_Mound_*_A`）。编队写成 杂杂杂枪枪弓。
7. 名额：`Director.Calms()` 是真时，引擎传给 `AttackersAllowed` 的 `extra` 减 1。
8. 奖励：三选一必含的那两个写在房间的 `offersOneOf`，`Offers()` 已经照办（W0），W2 不用再做；W5 交两个恩赐就行，名字写错了载入会说。

### 12.4 写字

一共四次。**没有失败，不影响任何标记**：写完和跳过，后面的话一样。

**台词怎么叫它**：一句台词写 `"write": "write_ch3_kuzunoha_sakichi"`。这一句说完、玩家按过继续以后，写字屏打开；写完接着说 `next` 的那一句。只许写在等按键的场景里：`room` `boss_defeat` `hub` `intro` `ending`。跳过对话的人直接到写字屏，写字屏再按一次跳过。

**`Content/Data/story/strokes.json`**

```json
{
  "version": 1,
  "characters": [
    {"char": "葛", "strokes": [
      [[0.16, 0.18, 0.040], [0.50, 0.170, 0.034], [0.84, 0.165, 0.050]],
      [[0.36, 0.08, 0.050], [0.370, 0.27, 0.030]]
    ]}
  ],
  "writings": [
    {"id": "write_ch3_kuzunoha_sakichi", "text": "葛叶左吉", "said": [
      {"after": 0, "speaker": "阿铃", "text": "……"},
      {"after": 12, "speaker": "左吉", "text": "……"}
    ]},
    {"id": "write_ch3_saku", "text": "朔", "hand": "朔", "said": []}
  ]
}
```

- **一个点是三个数**：`x` 向右、`y` **向下**，都在 0..1，左上角是原点，整个字落在 0.05..0.95 里；第三个数是那里的墨宽，占格子边长的几成，0.005..0.16（细处 0.02 上下，粗处 0.06 上下）。
- **一笔是一串点**，2 至 40 个，从落笔到收笔；相邻两点至少隔 0.005。次序就是书写的次序。笔锋靠宽度：起笔、转折、收笔多给几个点。点之间引擎用曲线连，不用自己插得很密。
- **一次转折算两段**：`WritingHand` 把方向偏开 45° 以上的地方切成段，一段推一个方向；短于 0.09 的钩和顿跟着前一段走，不用玩家单独推。所以写「横折」「竖钩」照字写就行，不要为了好推而改字形。
- `writings`：`text` 里每个字都要在 `characters` 里。`given`（可不写）= 打开时已经写好的前几笔，数的是整句的笔（第五章补「吉」的末笔用）。`hand`（可不写）= 握着他的手的人，写说话人的名字：这时推哪个方向都算，字走得慢。`said`：写完第 `after` 笔时说的话，0 是一打开就说，按 `after` 从小到大；写了 `given` 的，`after` 从 `given` 数起，比它小的不收（一打开就说的写 `after` 等于 `given`）；写着字说，不等按键，太密会连着排队，两句至少隔 3 笔。
- **怎样算推对**：摇杆、方向键（四个方向可以两个一起按）或按住鼠标拖，与这一段的方向差不超过 45° 就往前走，一段 0.1–0.5 秒，有人握着手（`hand`）时慢一倍；松手就停在那儿，不倒退。推反了笔不动，格子边上那一段的方向亮一下。
- **跳过**：和对话同一个键，按住。按满 0.65 秒，剩下的笔画 1 秒里自己写完，停 0.6 秒，收起；没说完的话不说了。`Done(true)`。
- **会玩的程序**（`-HataAutoplay`）一次照笔画推完，下一次跳过，轮着来；要推的方向问 `UHataScreens::WritingWants`。

**谁调谁**：`UHataFlow::TellFrom` 说到带 `write` 的那一句，玩家按过继续 → `UHataScreens::ShowWriting(id, Done)` → 界面用 `UHataSession::Strokes()` 拿字、`hata::WritingHand` 算推到哪儿 → `Done(bSkipped)` 只写进日志 → 下一句。没有这个 `id` 或没有这个文件时直接往下说，日志里一行 `writing … is missing`。写着字的时候镜头不动，左吉的身体演 `write_kneel`。

**一句台词带一声**：写 `"sound": "BellFar"`，这一句开始时 `UHataFlow::HearLine` 叫 `UHataFeedback::Cue`，不分远近地响一次（日志里 `heard`）；名字是 `SourceAudio/audio_events.json` 的 `cues` 里的一行，还没有这一行时不响，`validate_data.py` 提醒一句。账所末了外面敲钟（`line_ch3_room_alin_41`，`BellFar`）和她吹灯（`line_ch3_room_alin_45`，`LampOut`）就靠它。

### 12.5 占位数据

`Tests/Data/chapter3/`：`enemies`、`bosses`、`run`、`narrative`、`story`，都照 `DESIGN.md` 的数，名字全在。人物的身体在 `Content/Data/bodies/chapter3.json`，借的是现有的身体、姿势和剪辑。从渡口打到朔望倒下，在空地上：

```
-HataAutoplay=ch3 -HataAutoplayFast -HataSeed=1 -HataExtraData=<本仓库>/Tests/Data/chapter3
```

真文件放进 `Content/Data`，同名的占位文件就整个不算了，所以第一次提交先照抄占位的那一份，再改（11.2）。测试里用 `Chapter3.h`：`Placeholder3("run/chapter3.json")` 读一个文件，真的在就用真的，不在就用占位的；`Three()` 是三章合起来的全部。四个测试：`test_ch3_interfaces.cpp`（规则）、`test_ch3_names.cpp`（表里的名字真做得到：合拍、埋伏者自己的名额、后撤、藏身处、书架、无名冢必有的恩惠）、`test_run_chapter3.cpp`（1000 名程序玩家走全章）、`test_writing.cpp`（写字；`out/tests/test_writing <文件>` 单查一份 `strokes.json`）。

**并入的次序。** `run/chapter3.json` 要先于 `run/boons_samurai.json`：恩赐写着 `"fromChapterId": "ch3"`，没有这一章时载入会拒绝。W5 的分支上先带着 `-HataExtraData` 跑，测试本来就两份一起读。`run/chapter3.json` 又要 `enemies/chapter3.json` 和 `bosses/chapter3.json` 先在。

### 12.6 文件归属（第三章）

每个文件只有一个主人。别人的文件要改，写进报告。表里没有的归集成者。

| 包 | 独占 |
|---|---|
| W3b 敌人 | `EnemyCh3.cpp`、`Content/Data/enemies/chapter3.json`、`test_ai_ch3.cpp`、`BotsCh3.h` |
| W4b 朔望 | `BossTwins.cpp`、`Content/Data/bosses/chapter3.json`、`test_boss_twins.cpp`、`BotsTwins.h` |
| W5 恩赐 | `Boons.h`、`CombatBoons*.cpp`、`Content/Data/run/boons_*.json`、`test_combat_boon*`、`test_run_boons.cpp` |
| W2 跑局与目标 | `Run*`、`Save.cpp`、`PlayClock.cpp`、`Encounter.*`、`Content/Data/run/chapter*.json`、`doors.json`、`test_run*`（`test_run_boons.cpp` 除外）；W15 开工以前的 `test_pacing.cpp`；`HataAutoplay*` 里只管钟和冢的那一段（教程序拦人、把人引到桩边） |
| W14 剧情 | `Content/Data/narrative/`、`Content/Data/story/`、`Docs/STORY.md`、`test_narrative_chapter3.cpp` |
| W8b 城下 | `room_kit_town.py`、`kits/town.json`、`kits/town.materials.json` 与自己的 `fbx`、贴图 |
| W8d 天守 | `room_kit_keep.py`、`kits/keep.json`、`kits/keep.materials.json` 与自己的 `fbx`、贴图；`SM_RoomKeepShelf_A`、`SM_RoomKeepShelfBroken_A` |
| W6 人物与武器 | `SourceArt/scripts/character_*.py`、`build_character.py`、`assets_*.py`（12.1 的武器和冢里的六样东西）、`Docs/ART.md` |
| W7 动画 | `SourceArt/anim/`、`SourceArt/scripts/anim_*.py`、`HataAnim*`、`HataFighterVisual*`、`HataBodies.*`、`Content/Data/bodies/` |
| W11 引擎流程 | `HataFlow*`、`HataSession*`、`HataArena*`、`HataFighter.*`、`HataCharacter*`、`HataData.*` |
| W12 界面与写字 | `HataUi*`、`HataScreens*`、`SourceUi/`、`Writing.*`、`test_writing.cpp` |
| W13 声音与效果 | `HataFx*`、`HataFeedback*`、`SourceAudio/`、`Tools/Audio/`、`Content/Data/audio/`、`Docs/AUDIO.md` |
| W9 房间数据 | `SourceArt/rooms/room_ch3_*.json`、`room_kit_stake.py`（木桩、红线石）、`room_clips.py` |
| W10 存图（只有一人） | `Content/Hata/Maps/**`、`build_rooms.py`、`room_plan.py`、`shared.json`、`validate_rooms.py`、`HataRoom*` |
| W15 数值 | `Bots.h`、`Chapter*.h`、`Room.h`、`Shipped*.h`、`test_chapter.cpp`、`test_engine_loop.cpp`、`test_pacing.cpp`、`replay_hashes*.cpp`、`HataAutoplay*`（钟和冢的那一段除外）、`Docs/QA.md` |
| 集成者 | `Types.h`、`Json.h`、`Combat*`（恩赐除外）、`Props.cpp`、`Hazard.cpp`、`DefenceAim.cpp`、`Ai.*`、`AiShared.h`、`Enemy.cpp`、`Boss.cpp`、`*Load.cpp`、`Narrative.*`、`Content/Data/combat/`、`HataMarker`、`HataUnits`、`LICENSES/`、`Docs/ARCHITECTURE.md`、`Docs/DESIGN.md`、`Tests/Data/`、`Tools/QA/validate_data.py`、`validate_design.py`、`compare_replays.py`、其余测试 |

- **可以加自己那一行的共用文件**：`bodies/chapter3.json`（自己的人）、`audio_events.json`（自己的 `mechanicState`、`bodyMaterial`）、`combat/things.json`（自己的 `tag`）、`AiShared.h`（自己的声明）。一样一行，别动别人的。
- 改了 `HataCore` 的都要跑两遍，都必须 PASS：`python3 Tools/QA/compare_replays.py e1e888a --seeds 200`（第一章），`python3 Tools/QA/compare_replays.py 203d1f9 --chapter 2 --seeds 200`（第二章：整个闯关、玄斋逐刻、存档）。第二章的仗也不许变，除非包里写明；写明要变的，以后拿变过的那一次提交来比。
- `SourceArt` 上限 1400 MB，五章一共。新人物贴图至多 1K，共用的面至多 2K。

## 13. 第七轮：第四章的接口（W0）

设计在 `DESIGN.md` 2.5、2.8、3、4.3、5.3、5.6、5.7、7；这里只写名字、接口、文件和归属。第 11、12 节照旧有效，写法也相同：注释里的 `[W3c]` 这类标记 = 已声明、会读入和检查，**还没有作用**，由方括号里的包填，填好就删掉标记。数字以 `DESIGN.md` 的表为准，表和数据由 `validate_design.py` 对。

**包**：敌人 W3c（薙刀僧、阵太鼓），绯垣 W4c，恩赐 W5，剧情 W14，赤旗构件 W8c（K3），人物与武器 W6，动画 W7，引擎流程 W11，界面 W12，声音与效果 W13，房间 W9 / W10，数值 W15。**旗、坐着的兵、争旗、断后、友军的脑，规则都归 W0**，写在 `HataCore`，引擎照 13.4 接。

### 13.1 冻结的名字

此后不改名。要加新的，写进自己的报告。

**敌人**（`Content/Data/enemies/chapter4.json`，原型名 `monk`、`drummer`）

| id | 身体 / 姿势 | 招 | `tuning`（都可以不写） |
|---|---|---|---|
| `enemy_monk` 薙刀僧 | `monk` / **新 `naginata`** | `move_monk_sweep_1` 接 `move_monk_sweep_2`，`move_monk_drop`，`move_monk_butt`。`move_monk_muster` 第五章才写进数据 | `butt_after`（贴进内圈几次以后用石突，2）`guard_distance`（替鼓手守正面时离他几米，3） |
| `enemy_drummer` 阵太鼓 | `drummer` / **新 `drum`** | `move_drummer_beat`，`move_drummer_signal`，`move_drummer_stick` | `beat_every`（120）`signal_after`（每几拍一次连击，3）`signal_gap`（在场的人依次出手，相隔几刻，40）`keeps_from`（离玩家几米以外才肯打鼓，8） |

**友军**（`Content/Data/enemies/allies.json`，已经是真数据；格式同敌人，`threatCost` 写 0 = 永远不会被抽进编队，也不能写进房间）

| id | 身体 / 姿势 | 原型 | 招 |
|---|---|---|---|
| `ally_toothless` 豁牙 | `ally_toothless` / `spear` | `ally_hold` | `move_ally_thrust` |
| `ally_yahei` 弥平 | `ally_yahei` / `spear` | `ally_hold` | `move_ally_thrust` |
| `ally_saburota` 三郎太 | `ally_saburota` / `bundle` | `ally_shield` | `move_ally_shield` |

三个人是名单上最前面的三个。第五章再加的照这个写：`ally_matsukichi` 松吉、`ally_choshichi` 长七、`ally_genkichi` 源吉、`ally_sahei` 佐平、`ally_tomekichi` 留吉、`ally_kogo` 小吾。

**Boss**（`bosses/chapter4.json`）：`boss_higaki` 绯垣，身体 `higaki`，姿势 `spear`。招 `move_higaki_charge`、`move_higaki_cut_1` 接 `move_higaki_cut_2`、`move_higaki_sweep`、`move_higaki_fall`、`move_higaki_shoulder`、`move_higaki_plant`。机制一段一个：`higaki_runs`（往复）、`higaki_carries`（争旗）、`higaki_watched`（看着）。`tuning`：`runs`（一组几趟，3）`run_gap`（40）`halt_ticks`（架中、撞马、撞车以后停多久，150）`stopped_ticks`（被兵截住停多久，110）`tired_ticks`（第三趟后收招，96）`circle`（旗圈，5）`circle_step`（没砍倒一次大几米，1）`circle_most`（8）`circle_regen`（圈里他架势每秒回多少，28）`fall_posture`（旗倒他失多少架势，60）`fall_ticks`（愣多久，60）`men_most`（4）。后来脑里又加的：`walk_ticks`（走到道头最多花多久，260）`foot_ticks`（两组冲锋之间步战最多多久，300）`foot_rest`（打完一招歇几刻，另加 0–19 刻，26）`circle_rest`（他站在自己旗圈里时改用这个，14）`stands_ticks`（旗立着多久没人砍倒，圈就大一圈、多起来一个兵，480）`circle_harder`（没砍倒一次，旗立着时每招多打几点，4）`widest_heals`（圈到了头，他在圈里、你也在圈里时每秒回几点血，不超过进这一段时的血，4）`string_most`（把他引出圈，一串最多几招，4）`lure_ticks`（你在圈外待多久他才追出来，90）`hunt_ticks`（多久没打上一招，就冲着躲开的人跑一趟，脑里默认 300，数据写 240）`hunt_halt`（二、三段架住这一趟只停多久，20）`stays_ticks`（冲到人跟前以后留下来打多久再回旗边，300）`breath_ticks`（隔着马连打三下以后喘多久，90）。

**他的兵**没有新 id：`"men": [{"enemy": "enemy_spear_wall", "name": "…"}, …]` 四行写在 `boss_higaki` 里，次序就是 `man` 点的次序；`name` 是倒下时亮出来的名字，归 W14 定。身体由 `insteadOf` 换成赤甲（下面）。

**`mechanicState`**（动画、效果、声音照这个接；写成字面量；每一个都要在 `SourceAudio/audio_events.json` 有一行）

| 值 | 谁 | 什么时候 | 剪辑 |
|---|---|---|---|
| `monk_wide` | 薙刀僧 | 扫击起手第 0 刻：刃放平，拖到身后。横着闪躲不掉，看见它就贴进去或弹 | `monk_sweep_1` |
| `monk_back` | 薙刀僧 | 回扫起手第 0 刻 | `monk_sweep_2` |
| `monk_high` | 薙刀僧 | 直落起手第 0 刻：高举 | `monk_drop` |
| `monk_stands` | 薙刀僧 | 站到鼓手和玩家中间，刃尖朝人 | `monk_stands` |
| `drum_beat` | 阵太鼓 | 一拍起手第 0 刻：双槌举起 | `drum_beat` |
| `drum_on` | 阵太鼓 | 拍落下以后，到下一拍为止：同伴快一倍，挨了刀的踉跄减半，起了手的招砍不断，名额 +1。鼓声就是这一刻 | — |
| `drum_signal` | 阵太鼓 | 连击三声起手 | `drum_signal` |
| `drum_dead` | 阵太鼓 | 他站在玩家的旗圈里，拍落下了没有声音：60 刻，低头看鼓 | `drum_dead`，W13 只给一声槌子碰皮的闷响 |
| `drum_away` | 阵太鼓 | 退到阵幕后面，或退开玩家 | — |
| `higaki_charge` | 绯垣 | 冲锋起手第 0 刻，到这一趟收招为止 | `higaki_charge` |
| `higaki_turns` | 绯垣 | 两趟之间的 40 刻，在阵幕前转身 | — |
| `higaki_halted` | 绯垣 | 被架住、被兵截住、撞上马或粮车 | `higaki_halted` |
| `higaki_carry` | 绯垣 | 二段：拔起军旗，扛着走，到插下为止 | `spear_run` 类，旗在肩上 |
| `higaki_planted` | 绯垣 | 旗插下那一刻起，到倒下或再拔起为止：他的圈亮着 | —，插旗是招 `move_higaki_plant` 自己的 `higaki_plant` |
| `higaki_calls` | 绯垣 | 旗没被砍倒，叫起来一名兵，60 刻 | — |
| `higaki_pole` | 绯垣 | 旗被砍倒，愣住的 60 刻 | `higaki_halted` |
| `higaki_alone` | 绯垣 | 三段：把旗插回土台，挥手叫兵坐下；此后一直是它 | `higaki_seat_men` 一次 |
| `last_words` | 绯垣 | 打完：递出采配和旗（引擎设，同玄斋） | `higaki_give` |
| `man_sits` | 坐下的兵 | 坐着，从坐下那一刻起。**规则设**（`CombatWorld::Seated`，13.2） | `soldier_sit` |
| `man_rises` | 站起来的兵 | 换主以后头 36 刻：停住，撑地起身 | `soldier_rise` |
| `man_turns` | 站起来的兵 | 接着的 24 刻：转向新的对手，脱笠（或戴回去），应一声。声音在这一刻 | `soldier_answer`，枪兵 `soldier_answer_wall` |
| `ally_shield` | 三郎太 | 竹束立在身前跟着走 | `bundle_plant` |
| `ally_falls` | 友军 | 倒下的那一刻，引擎设；屏上亮他的名字 | `<姿势>_death_front` |

**剪辑**（7.3，第四章这一批）：`monk_sweep_1` `monk_sweep_2` `monk_drop` `monk_butt` `monk_stands`；`drum_beat` `drum_signal` `drum_stick` `drum_dead`；左吉 `flag_plant`（26 刻，旗在第 20 刻立稳）`flag_pull`（18 刻）`flag_drop`（旗倒时他踉跄一下，只在闲着时演）；绯垣 `higaki_charge` `higaki_charge_tired`（一组的第三趟）`higaki_tired`（第三趟以后撑着枪喘）`higaki_halted` `higaki_cut_1` `higaki_cut_2` `higaki_sweep` `higaki_fall` `higaki_shoulder` `higaki_plant` `higaki_seat_men` `higaki_give`；兵 `soldier_sit`（循环，坐着）`soldier_rise`（36 刻，新加：7.3 里的 `soldier_stand` 是哨兵站着的姿势，已经用掉了）`soldier_answer`（24 刻，转身、脱笠、应一声；坐、起、应三个各有一个枪兵的 `_wall`）；群众 `embroider` `embroider_talk`（坐着绣，新加）`board_boat`（往船舷走六步，新加）。`monk_muster` 归第五章。

**姿势**：新增两套，`naginata`（薙刀僧）和 `drum`（阵太鼓，鼓吊在身前，两手各一槌）。绯垣和友军的枪用 `spear`，三郎太用 `bundle`。

**身体**（`bodies/chapter4.json`，已经在，借的是现有的剪辑；说话人的名字与台词一字不差）

| id | 是谁 | 姿势 |
|---|---|---|
| `monk` `drummer` `higaki` `ally_toothless` `ally_yahei` `ally_saburota` | 上面。`higaki` 的 `names` 是 `绯垣`；`drummer` 的是 `鼓手`：标牌上叫阵太鼓，说话时叫鼓手，打完以后镜头照这个名字找他 | — |
| `red_wall` `red_swarmer` | 赤甲兵两种，规则里仍是 `enemy_spear_wall`、`enemy_ashigaru_swarmer`，写着 `insteadOf` 和 `inRooms`（11.3），这几间房引擎自己换上：`room_ch4_marching_camp` `_red_ridge` `_name_tent` `_horse_fence` `_dyke` `_red_camp` `_red_guard` `_flag_field`。其余房间里是无旗军，照旧 | — |
| `embroiderer` `embroiderer_b` `embroiderer_old` | 绣旗棚里的人：女、女、老人。说话的那个写 `names`：`绣旗的女人` | `kneel`，有了剪辑换 `embroider` |
| `red_sitter` `red_sitter_b` | 坐着歇的赤甲兵，不进规则的静态人像 | `squat` |
| `ferry_folk` `ferry_folk_b` `ferry_folk_c` | 渡口等船的六个人，三张脸轮着用，状态 `board` | `stand` |

已有的照旧：`hiiragi` 柊木、`genkei` 严景、`toothless` 豁牙（不打的时候）、`peddler` 行商、`otsune` `yoichi` `kahei` 等。**同一个人两具身体**：渡口里豁牙说话用 `toothless`，令下以后同一个地方换成打仗的 `ally_toothless`，两具的脸和衣服要一样。剧情还要别人，在 `STORY.md` 的人物表里写名字，自己在 `bodies/chapter4.json` 加一行。

**武器和旗**（支点在主手，+X 朝尖端，+Z 朝上，米；旗的支点在地面，+Z 朝上）

| 网格 | 总长 | 前端 / 后端 | 握处半径 | 另外 |
|---|---|---|---|---|
| `SM_Naginata_A` 薙刀 | 2.35 | 1.35 / −1.00 | 0.0165，左手在支点后 0.65 | 刃长 0.48，反翘，黑漆柄，铁石突；插座 `Tip`、`Butt` |
| `SM_DrumStick_A` 鼓槌 | 0.36 | 0.26 / −0.10 | 0.012 | 左右手各一支 |
| `SM_JinDaiko_A` 阵太鼓 | 鼓面 0.46，厚 0.30 | 支点在鼓身中心 | — | 吊在身前的木架和肩带一起做；鼓面朝上斜 30°；没有家纹 |
| `SM_HigakiSpear_A` 绯垣的大枪 | 3.40 | 1.90 / −1.50 | 0.0185，左手在支点后 0.75 | 由 `SM_GonzoSpear_A` 改：红漆褪成暗褐，去掉鬃毛 |
| `SM_Saihai_A` 采配 | 0.42 | 0.30 / −0.12 | 0.011 | 纸条一束，边上发黄；第五章左吉用同一件 |
| `SM_SakichiBanner_A` 左吉的旗，立着 | 2.70 出地面 | 支点在地面，入地 0.25 | 旗杆 0.016 | 布 0.55 × 1.60，本白，**什么也没有绣**；`SM_BannerRolled_A` 展开的样子；布用材质里的风 |
| `SM_SakichiBannerDown_A` 倒了的旗 | 2.95 | 支点在插的那一点，倒向 +X | 同上 | 杆从离地 0.4 处劈开 |
| `SM_BannerRolled_A` 卷着的旗 | 已有 | 0.85 / −0.45 | 0.016 | 旗在手里时斜背在左吉背后；插、拔的时候在右手 |
| `SM_RoomRedBanner_A` `_B` `_C` 军旗 | 出地面 4.20 | 支点在地面 | 旗杆 0.035 | K3。A 绣满名字，B 空的，C 全黑；4.3 用 A；二段绯垣扛着的是同一件 |
| `SM_RoomRedNobori_A` `_B` `_C` 小赤旗 | 出地面 2.40 | 支点在地面 | 0.014 | K3。`room_ch4_red_camp` 要占的那一面用 `_A` |
| `SM_RedHat_A` 赤甲兵的笠、`SM_WhiteCord_A` 白绳 | — | 头骨 | — | 赤甲两种身体的 `wear` 里各一件：站到你这边时引擎藏掉笠、露出绳；换回去就反过来 |

**打得坏和打不坏的**（`combat/things.json`，已经加好两行）：`horse` 倒毙的战马 `SM_RoomRedHorse_A`，`cart` 翻倒的粮车 `SM_RoomRedCart_B`，碎了 `SM_RoomRedCart_C`（立着的 `SM_RoomRedCart_A` 只是摆设）。马防栅 `SM_RoomRedFence_*` **不要 `Cover` 标记**：它挡人、挡冲锋，不挡箭。做法是碰撞壳不高于 1.10 米（引擎在 1.30 米高处扫箭），核心不知道它在那儿。

**恩赐**（`run/boons_hatamoto.json`，`minRank` 都是 `hatamoto`，都写 `"fromChapterId": "ch4"`；稀有度见 2.8）。行为名按这个次序加在 `CombatBoons.cpp` 清单的末尾：

| 恩赐 | 流派 | `behaviour` | 靠哪儿做 |
|---|---|---|---|
| `boon_wide_cloth` 宽旗 | 旗印 | `banner_wide` | `Fighter::def.banner.radius` |
| `boon_deep_pole` 深桩 | 旗印 | `banner_deep` | `def.banner.hits`、`.wearHeavy`（冲锋算重击；爆炸是另一个数，不变） |
| `boon_no_banner` 不举旗 | 旗印 | `banner_none` | `BannerPlanted` 这一间没有来过；`def` 的速度和气力回复 |
| `boon_bait_cloth` 饵旗 | 旗印 | `banner_bait` | `def.banner.decoyTicks`；`Prop::given`，打它的人看 `PropHit` 的 `who` |
| `boon_name_thread` 绣名 | 旗印 | `banner_names` | `CombatWorld::InBanner(id)`、`BannerFallen` |
| `boon_carried_banner` 背旗 | 旗印 | `banner_carried` | `BannerPulled`；`CombatHooks::OnBanner` 改收益 |
| `boon_fallen_fire` 倒旗火 | 怨火 | `banner_fire` | `BannerFallen` 的 `at`，`AddHazard` |
| `boon_banner_hedge` 旗下枪列 | 竹枪 | `banner_hedge` | `InBanner`；`Contact` |

**标记**：剧情 `flag_ch4_alin_in_keep`（`room_ch4_marching_camp`）`flag_ch4_red_names`（`room_ch4_name_tent`）`flag_ch4_betrayed`（`room_ch4_night_meeting`）`flag_ch4_first_order`（`room_ch4_ferry`，豁牙的组应下令的那一段对话）；代码写的 `flag_ch4_cleared`，六个人都上了船 `flag_ch4_boat_full`（渡口那间房的 `wellFlag`，立了就不撤）；教学 `flag_lesson_banner`。目标 `flag_ch4_goal`。夜会里要问 `flag_ch3_mound_son`。只有台词自己设、自己问的归 W14，写在 `STORY.md`，这里不列。这一章没有线索，也没有隐藏房。

**房间**（16 间；地图 `/Game/Hata/Maps/Ch4/L_ch4_<名>`）和它必须有的标记。所有房间照通用约定（一个起点、三扇门、一个领奖处、六个以上敌人出生点）：

| id | 名 | `ground` | 必须有的 `Point`、`Cover` |
|---|---|---|---|
| `room_ch4_marching_camp` | 出征营地 | lane cover | `Cover` ≥3；中央要有一块 9 米宽没有东西的平地，好插旗 |
| `room_ch4_red_ridge` | 赤旗岭 | lane | — |
| `room_ch4_fallen_camp` | 弃营 | lane cover | `drum` 0–1（阵幕后面），`Cover` ≥3 |
| `room_ch4_name_tent` | 绣旗棚 | lane | — |
| `room_ch4_horse_fence` | 马防栅 | lane cover | `Cover` ≥3；栅栏两段，中间留 2.5 米的口，两头绕得过去 |
| `room_ch4_sutler` | 随军行商 | — | — |
| `room_ch4_dyke` | 堤上 | lane | `drum` 0–1（堤的两头） |
| `room_ch4_field_kitchen` | 野灶 | — | — |
| `room_ch4_night_meeting` | 夜会破寺 | cover | `Cover` ≥3 |
| `room_ch4_bamboo_line` | 竹束阵地 | lane cover | `drum` 0，`Cover` ≥4：竹束，`Order` 3 |
| `room_ch4_empty_village` | 空村 | lane cover hide | `hide` 0–2，`Cover` ≥3 |
| `room_ch4_burnt_granary` | 粮仓 | lane cover | `Cover` ≥3 |
| `room_ch4_red_camp` | 赤甲前阵 | lane cover | `banner` 0（小赤旗，半径 0.3），`drum` 0，`Cover` ≥3 |
| `room_ch4_red_guard` | 赤甲近卫 | lane | `drum` 0–1 |
| `room_ch4_ferry` | 渡口断后 | lane cover | `boat` 0（码头伸到船边的那一点；进门的 `start` 离它至多 10 米，DESIGN 5.7），`post` 0–1（断后的两个人站的地方，朝向 = 敌人来的方向，离 `boat` 4–6 米），`queue` 0–5（等船的六个人），`Cover` ≥3 |
| `room_ch4_flag_field` | 军旗原 | — | `banner` 0（土台中央），`man` 0–3（坐着的兵，离旗 2.5–4 米，朝旗），`plant` 0–2（二段他插旗的三处，两两相隔 ≥8 米，离圈边 ≥3 米），`run` 0–1（冲锋道两端，朝里），`Cover`：`horse` 0（离旗 6 米，打不坏）、`cart` 0–1 两辆（圈边，`Order` 3） |

- **新的 `Point` 用途六种**：`drum` 鼓手愿意站的地方；`post`、`queue`、`man`、`plant`、`run` 如上表。`banner`、`boat` 早就留着，现在用上了。写了鼓的编队而房间没有 `drum` 点也行，鼓手只会离玩家远远的。
- **旗要地方**：旗的圈半径 4.5 米。每间有打斗的房至少要有两处能让整个圈落在平地上。

**门上、屏上的字**

| 哪儿 | 字 |
|---|---|
| 章名 | 赤旗 |
| Boss 房 `healsText` | 先把伤裹好 |
| 晋升 `rankDecisions.hatamoto` | 已有。引擎会填 `{plant}` 以后改成「立旗：按 {plant} 插下，走近再按一次拔起。立在哪儿，守到几时，从此由你决定。」（`doors.json`，见 13.4） |
| 晋升 `rankDecisions.taisho` | 采配：往后有人听你的令。叫谁去，叫谁留，从此由你决定。（`doors.json`，已经加好） |
| 教学条 `flag_lesson_banner` | 按 `{plant}` 插旗。要点：身边有两个以上的人才插；离旗杆站开半步，别让刀连旗一起扫了（用字归 W12：前一条在打斗里教，后一条写在「记号」页的「旗杆上的格」里，一行放不下两件事） |
| 渡口的令 | 谁留下（按 `{interact}`） |
| 令以后，船边 | 上船 |
| 占旗的进度 | 旗顶上小圆牌外的一圈，90 刻走满，挨了刀就断成点；归谁、这会儿该做什么，写在血条底下一行（W12，见 `DESIGN.md` 7.5） |

**房间里的话**（`LineDef::scene` 新加的，都不等按键）：`encounter_order`（`Asks`：该谁留下）、`encounter_ordered`（`Ordered`：两个人应声）、`encounter_boarded`（每上船一个问一次）、`encounter_full`（六个人都上了船）、`encounter_fallen`（断后的人倒下一个问一次）、`encounter_seized`（小赤旗到手，那个人坐下）、`field_yours` / `field_his`（军旗原换主，兵应声）、`field_fallen`（二段他的旗被砍倒，他喊部下的名字）。`encounter_left` 也用在渡口：令下以后他自己先上了船。

### 13.2 规则：旗、坐着的兵、争旗、鼓

鼓在 `Ai.h`、`AiShared.h`、`Ai.cpp`；其余全在 `Source/HataCore/Private/Banner.cpp`，声明在 `Combat.h`。

**左吉的旗**
- **数**都在 `combat/player_moves.json` 旗本那一套的 `banner` 里（`BannerDef`），`ApplyKit(身体, 一套, later, 身份, 带旗)` 的第五个参数是真才给他：问 `ReachedChapter(content, 这一趟的章, kit.banner.fromChapterId)`。第一至三章里旗本没有旗，那几章是量过的。**引擎和程序玩家都只叫一个**：`HeroFor(content, 身体, kits, 身份, 章)`（`Run.h`），它替你问完两次。
- **键**：`Submit(他, {CommandKind::Plant})`，**按着的每一刻都交**，不要只交按下的那一刻。头一刻算点按：旗在手里就插；旗立着而他在 1.5 米内就拔。离得更远，连着按满 40 刻是弃旗。按着的时候照样能走、能打：`Plant` 不占别的命令的位置。
- **插和拔是两招**，`move_player_flag_plant`（20/1/5）和 `move_player_flag_pull`（12/1/5），不伤人，没有新的 `Phase`；`OnMove` 和剪辑照普通的招接。起手里挨了打（没弹开、没闪开的，挡不了：他没举刀）就断，旗还在手里或还立着，不用等。
- **立在哪儿**：身前半米；那儿有立着的掩体就往回收，最近收到脚下。墙归引擎：收到 `BannerPlanted`，从他脚下往旗杆扫一次，中间有墙就 `LandProp(旗, 墙这边)`，同一面旗挪过来，不报事件。
- **一次插拔只落一次**：落地那一刻挨了打、停在原地，旗又在这几刻里倒了，也不会白送第二面；拔也一样。
- **看**（都是 `const`）：`BannerOf(id)` 立着的那面（`Prop*`，没有是空）；`Prop::hitsLeft` 剩几撑；`Prop::given` 真 = 已经丢给敌人当饵；`Fighter::plant`：`wait` 还要等几刻才能再插，`held` 按住了几刻（弃旗的进度 = `held / def.banner.holdTicks`）；`InBanner(id)` 他这一刻拿着圈里的好处没有（要有两个敌人）；`DrumSilent(at)`：这儿的鼓打不响。
- **好处** `BannerGains {staminaRegen, guardShare, postureShare}`，每一步算一次，存在 `Fighter::gains`。钩子 `OnBanner(world, self, gains)` 在这时改它，没有旗、不在圈里也会问（背旗）。
- **事件**：`BannerPlanted`、`BannerPulled`（回到手里）、`BannerLeft`（丢给敌人）、`BannerFallen`（`thing` 是哪一面，`who` 是旗的主人，`at`，`id` 是 `banner`）、`BannerBack`（饵的时间到了，又在手里）；挨一下是 `PropHit`，倒的时候不报 `PropBroken`。
- **旗杆**挨的是「扫过它」的招，不管那一刀打没打中人：普通 −1，重击和冲锋 −3，罐子和火药桶 −3；不可挡、不可闪照普通算。箭、弹丸从旗旁边过去，射道也一样，都不伤它、也不被它挡。自己人的刀不算，左吉自己的也不算。
- **存档**里没有旗：中途关掉游戏，这一间从头打，旗在手里，也不用等。
- **敌人不用知道旗**。唯一的例外写在 `ThinkEnemy` 里，对谁都一样：`Prop::given` 是真时，4 米内的人转过去打它；手里没有近身招的（弓手、焙烙手）不理，已经藏起来的乱波不理，首领不上当。铁炮足轻有枪托，所以会放下枪去砸旗，最傻的就是他（DESIGN 2.5 的表）。
- 丢了的旗不给收益，不压鼓，不多招一个人；当饵时被砍倒不失气力，只等 `decoyCooldown`。弃旗要在旗立着时按下、人在 1.5 米以外、连着按满 40 刻。
- **不伤人的招碰不到人**：`MoveDef::touches`，载入时按数据定，数据里不写。鼓的 `range` 14 米是听得见的远近，不是打人的远近；不会有 `CombatEvent`，不算闪开，也不会打断插旗和争旗的数。

**坐着的人**：`Fighter::out` 与 `Fighter::seated`。打不到、锁不上、没有血条、不占名额、不算敌人、不算打倒，恩赐也不认他。
- `SitDown(id)`：坐下，战斗开始前（军旗原的四个兵，`SeatField` 替你叫）和半路都是它，自己不报事件；`SatDown` 只在争旗的规则叫兵坐下时报。`Rise(id, team)`：坐着的站起来，60 刻以后替 `team` 打；这 60 刻里仍旧谁也打不到他。`Seated(id)` 问他现在演什么：`man_sits`、`man_rises`（36 刻）、`man_turns`（24 刻），空 = 照常；站着的兵换边，60 刻全是 `man_turns`。事件 `SatDown`、`Rises`（开始起身）、`TeamChanged`（站好了）。
- **同一具身体倒两次，恩赐只算一次**（4.3 第四条）：`BoonEffects` 自己记着谁已经倒过，`Killed` 照报。进房间时坐着的人不算倒过，他起来以后第一次倒下照算。
- `Fighter::name`：倒下时亮出来的名字。玩家这边有名字的、或者 id 以 `ally_` 开头的人倒下报 `AllyFell`，`id` 是名字，没有名字就是 `def.id`。

**争旗**（军旗原；一个世界至多一面）
- `RaiseField(FieldDef, 哪儿)` 立起来（军旗原由 `SeatField` 叫，声明在 `Ai.h`）；`Field()` 看：`owner`（`FieldOwner::Nobody / Player / Enemy`）、`progress`（0–90）、`at`、`prop`、`carried`。每一步规则自己数：左吉在 2 米内、没有踉跄、30 刻里没挨过打，就数一刻；他自己的旗插着、圈盖住军旗，也数，不管他在哪儿。两样同时有也只数一刻。数满 90 就换到玩家手里。这一条单独是 `CombatWorld::Wins(他, 旗在哪儿, 半径, 停几刻)`，`seize` 也用它，所以两处数法一样。
- `GiveField(owner, 几个兵, open = true, by = 谁)`：换主，兵跟着坐下或站起来，事件 `FieldTaken`（`id` 是 `nobody` `player` `enemy`）。`open` 为假 = 从此谁也争不到。W4c 也用它：旗回到绯垣手里、三段叫兵坐下。
- `JoinField(id)`：这个人是旗边的兵。`FieldLord(id)`：谁是绯垣；旗在他手里时他受的架势减半，由规则做。
- `LiftField()`、`PlantField(哪儿, 几撑, 圈几米 = 0, 架势每秒回多少 = 0)`：二段他拔起来、插下去。写 3 撑，左吉每一刀去 1，三刀倒，报 `FieldFallen`；写 0 就砍不动，一段、三段用它。后两个是他那个圈（`circle`、`circle_regen`）：旗是他的、立着、他人在圈里，架势就按这个数回，由规则做，脑不用改自己的 `def`；倒了、拔了、归了你就没有。大小在 `Field()->circle`，画面照它画。
- `FallTogether(队)`：首领倒下，他这边站着的、躺着的一起死；**正在替他站起来的坐回去**，不会再冒出两个敌人。
- 名额由 `AttackersAllowed` 自己看：旗在你手里 1，在他手里 3，无主 2；左吉的旗照样另加 1。
- 冲锋穿过两名以上站着的兵就停：**[W4c]**，`MenAhead(world, 谁, 几米)`（`AiShared.h`）数得出来，**只数旗边的兵**（`JoinField` 过的），左吉自己和别的友军不算。截住他的那一刻，脑做两件事：`Inflict(他, 第一名兵, 那人剩下的血, 0, 招名)`，规则自己报 `WentDown` 和带名字的 `AllyFell`；再 `Break(kNoFighter, 他, stopped_ticks, …)`。脑平常不许伤别人，这是写在 `Ai.h` 里的一个例外。

**鼓**（脑归 W3c；`test_drum.cpp` 用第一、二章的人量过）
- **一拍**：`move_drummer_beat` 落下的那一刻，先问 `DrumSilent(自己的位置)`，不哑才 `tokens.Drum(现在 + beat_every, 自己, 自己的位置, 那一招的 range)`。到那一刻为止名额 +1（几面鼓也只加 1），`range` 以内的同伴**从一招到下一招的间隔减半**：`Attend` 替每个人数着听见了几刻，`WantsTurn` 把听见的每一刻当两刻算，想的次数也加倍。招本身一刻也不快，起手、收招照旧，所以本来就几乎不歇的人快得少（量到的：杂兵 2.0 倍、竹束手 2.0、弓手 1.8、枪列和冲锋手 1.4；圈外一刻不差）。还有两样，也在 `Attend` 里（W3c 加）：听得见鼓的人挨了刀，`staggerTicks` 只剩一半；起手和落刀时 `staggerImmune` 每刻至少是 2，砍不断。弹、撑、破防和 `Inflict` 自己定了长短的踉跄都不变。打鼓的人倒下，`Attend` 当刻就让它停；自己叫停用 `Drum(0, 自己)`。被友军缠住的鼓手照样响，被缠住的人照样听得见。
- **三声**：`move_drummer_signal` 落下的那一刻叫 `CallInTurn(m, range, 现在 + 120, signal_gap)`：范围里站着的、没被缠住的同伴，离你最近的先来，正打着的排最后，各得一刻，相隔 `signal_gap`。轮到之前他不出手，提前走近，算好起手、箭的飞行和冲锋的路程，**招落在自己那一刻上**；最后一个落地以前，没被叫到的也不插进来（被友军缠住的照打他的）。被打出踉跄的人不等了，马上还手。第一刻至少留 120 刻给他们收招。返回叫到几个。两个同类的人各量 120 次：你站着不动，枪列、杂兵、竹束手 120 次都落在自己那一刻，弓手 115，冲锋手 83；要先装药、藏身、站定的那几种（乱波 60、剑客 40、焙烙手 32、捕手 25、铁炮 20）多半赶不上，赶不上就跳过这一次。你一直绕着走：杂兵 120、竹束手 107、弓手 82、枪列 56，冲锋手 0。和鼓手同组的几乎都是前五种和薙刀僧（他用 `TakeTurn`，接上脑以后再量）；只有竹束阵地和牌组里各一组带着焙烙手、铁炮，他们跟不上拍子，照自己的来。
- **自己写脑的人**：用 `WantsTurn` 和 `TakeTurn` 就什么也不用管。不经过 `TakeTurn` 就出手的，每一刻自己问 `OutOfTurn(m, 招)`，是真就站着等。

### 13.3 守旗、争旗和断后：谁叫谁

三种新的目标都在 `Encounter.cpp`，和守钟、引归一样由 `EncounterDirector` 报事件。

**`hold_banner`**（`room_ch4_marching_camp`，5.3 的「守旗 300 刻」；5.7 原来六种里没有，是第七种）：`{"kind": "hold_banner", "ticks": 300, "pace": 0.85}`。编队一开始就在场上；`Shape(def)` 让他们慢一成半。`State().progress` 是一共守了多久：旗立着、没丢给敌人、**他自己在圈里**（`banner.radius`），才数一刻；走出去就停，回来接着数。原来只要旗立着就数，插一面旗跑到远处等十秒，40 场全算守住。立满：`Done`，`well` 为真。没立满人就打光了：`Done`，`well` 为假。旗倒了接着数，不清零。界面在他出圈时把进度压暗。

**`seize`**（`room_ch4_red_camp`）：`{"kind": "seize", "ticks": 90, "radius": 2}`。编队一开始就在场上，一间普通的仗。占的数法同军旗。数满：`Seized`（`point` 是 `banner`，`who` 是离旗最近的敌人；引擎叫 `SitDown(who)`，问 `encounter_seized`），再 `Done`，`well` 为真。没有占就打光了：`Done`，`well` 为假。

**`rearguard`**（`room_ch4_ferry`）：`{"kind": "rearguard", "need": 6, "every": 240, "radius": 3, "waveEvery": 300, "budget": 4, "men": ["ally_toothless", "ally_yahei"], "wellFlag": "flag_ch4_boat_full"}`。
1. `ReplacesPlan(rearguard)` 是真。第一步报 `Wave`（编队最前面的两个人）和 `Asks`：屏上亮「谁留下」，问 `encounter_order`。令没下之前谁也不上船，`State().asks` 是真。
2. 玩家在码头（`boat` 点，2.5 米内）按交互，引擎叫 `Director.Order()`。下一步报 `Ordered`（问 `encounter_ordered`），再给每个人一个 `Comes`：`point` 是他的 `post`，`enemies` 里是他的 id，**`side` 是 `Team::Player`**。引擎把他加在那个点上，叫 `Joined`。没有人按也不会卡住：600 刻以后他们自己站出来。
3. 从这时起，码头 3 米内没有站着的敌人，就每 240 刻上船一个：`Boarded`，`count` 是第几个（`queue` 点按次序空出来），问 `encounter_boarded`。有敌人在，只停不清零。
4. 每 300 刻一波，两个人：先是编队里剩下的，按次序；不够两个就从这一组里抽一个补上，用完了两个都抽；有抽的那一波，合起来不超过 `budget`。场上的敌人至多 4 个，满了就等。
5. 第六个人上了船：`Done`，`well` 为真，问 `encounter_full`。此后不再来人，剩下的打完，房间安静，`FightWon()` 多还 30 血（5.7）：小吾从船上抛来一只水葫芦。
6. 令下以后，他自己也可以走：在码头再按一次交互，引擎叫 `Director.Leave()`：报 `Left`、`Done`，`well` 为假；场上的敌人不再算数，引擎直接安静下来。下令和上船是同一个键，所以**令后 90 刻里 `Leave()` 不算数**，手快按了两下不会把自己送走；`State().mayLeave` 是真以后才亮「上船」。**六个人没到齐就走，不算打赢**（5.7）：`EncounterDone` 之后 `Offers()` 是空的，引擎不开三选一，直接放他走；那一组和里面的敌人不记进 `seenGroups`、`metEnemies`。
7. 断后的两个人能被打倒（`AllyFell`，问 `encounter_fallen`）。**他们无论如何都会倒下**：`RunDirector::EncounterDone` 把 `men` 记进 `RunState::fallen`，不管这一仗里他们倒没倒；那是话里说的，不演。
8. `post` 不够、没有 `boat` 点：照普通的一仗打。

**友军的脑**（`EnemyAllies.cpp`）：`ally_hold` 缠住一名敌人，跟他保持一枪的距离，刺，离自己站的地方至多 6 米（缠不住弓手，他退得快，DESIGN 3.7）；`ally_shield` 举着竹束走在左吉前面，挡来弹。引擎给他们的目标照旧来自 `ChooseTarget`；绯垣的兵站到你这边时用的还是自己的脑。

### 13.4 引擎要接的，一个文件一个文件

流程、场子、角色、自动玩（`HataFlow*` `HataArena*` `HataSession*` `HataCharacter*` `HataAutoplay*`）已经接好，照下面做的，做法见 13.7；别的文件看各自的提交。第四章的数据在 `Content/Data` 里，编辑器里直接读得到；地图没有齐以前 `LeaveOutUnfinished` 让它留在成品外面，前三章不受影响。

| 文件 | 要做的 |
|---|---|
| `HataData.cpp` | 已经有了：`LeaveOutUnfinished` 略过缺地图的章和它后面的章；恩赐写着的 `fromChapterId` 哪个文件里都没有时，`LeaveOutStrays` 略过它，编辑器里也一样，所以 `boons_hatamoto.json` 比 `run/chapter4.json` 先到，游戏照样开得了，只是没有这八个。`validate_data.py` 和冒烟测试不略过，章没到齐就报错：13.5 的次序仍旧算数。**剧情没有略过**：`narrative/chapter4.json` 里只看 `flag_ch3_cleared` 的话，没有第四章时也会在据点说出来，所以 W14 的条件里要带第四章的旗标。打包以前看一眼：第三章打完，据点的船上没有第四章，晋升照旧是旗本 |
| `HataFxTour.cpp` | `Own()` 自己填 `Catalog.threatCosts`，友军进不了 `RunCatalog::allies`，第四章的 `run` 一放进来就报 `room_ch4_ferry: encounter.men: unknown ally ally_toothless`。照 `HataSession.cpp` 的写法：每一条 `LoadEnemy(One, Def)`，再 `Catalog.Add(Def)` |
| `HataSession.cpp` | 214 行一带的 `ApplyKit(…, ReachedChapter(…), Rank)` 换成 `HeroFor(Content, Base, Kits, Rank, ChapterId)`；`RunCatalog::Add` 自己会跳过友军 |
| `HataCharacter.*` | 新动作 `Plant`（R / RT）：按住时每一刻 `Submit({CommandKind::Plant})`；身份不够、`def.canPlant` 为假时不交。`EHataAct`、`EHataUiAct`、键位设置各加一项 |
| `HataArena.cpp` | `ThinkAll`：`Seated(id)` 不空的身体不问脑，把它当 `mechanicState` 播；`bSat` 改成问它。`AddBoss` 以后：`BossDef::men` 不空就在 `man` 点上各加一个，再叫 `SeatField(world, *BossDef, Boss, Men)`（`Ai.h`），它立旗、认绯垣、让兵坐下。每一步给每一个 AI 身体用 `ChooseTarget` 挑目标：友军要它，被友军缠住的敌人也要它，不然还是朝左吉去。`Director.Step` 的第三个参数写 `StillToCome()`，不然守旗、争旗会在下一波来以前就算没做好。守旗时编队里每一个人都先过 `Director.Shape` 再加进世界。`Seized` 有 `who` 就叫 `SitDown(who)`。渡口的 `Left`：场上的敌人不再算数，房间直接安静。`Comes` 事件看 `side`：玩家这边的加在自己的 `post` 上、`Team::Player`。`BannerPlanted`：从他脚下往旗杆扫一次，有墙就 `LandProp`，和罐子同一个叫法。`Standing()`、`Decided()` 只数 `Team::Enemy`。锁定、血条跳过 `out` 的人已经有了 |
| `HataFlowRoom.cpp` | `GoalSays` 加 `Seized`、`Asks`、`Ordered`、`Boarded`、`Left`；渡口的交互键：`State().asks` 时叫 `Order()`，`State().mayLeave` 时叫 `Leave()`，都不是就没有提示；`WorldEvents()` 里的 `AllyFell`、`FieldTaken`、`FieldFallen` 接到上面的场景 |
| `HataFighterVisual*`、`HataAnim*` | 旗的两招和 `man_*` 的剪辑；`Rises` 时换笠和绳；旗在手里时背着 `SM_BannerRolled_A` |
| `HataFx*` | 旗：立着的网格、草伏倒的一圈（半径 `def.banner.radius`，只在 `InBanner` 时压得更低）、倒下、当饵时的布；军旗底下的进度圈；二段军旗周围他的圈，半径 `Field()->circle`（5 到 8 米，每插一次大 1 米，0 = 没有），`owner` 是 `Enemy` 时才画，旗每次插下时重画；鼓点的尘（14 米，`drum_on` 那一刻） |
| `HataUi*` | 旗的三点、离旗方向（3 米以外）、不能插时的倒数、弃旗的进度；占旗进度；渡口「谁留下」；倒下的人的名字；谁听得见鼓（问 `AHataArena::HearsDrum`，鼓手的 `drum_on` 在下一拍起手时就没了，那时他们还听得见）；`flag_lesson_banner` |
| `HataFeedback*`、`SourceAudio` | 上面每个 `mechanicState` 一行；`prop.Banner` 已有；`encounter` 加 `Seized` `Boarded` `Asks` `Ordered` |
| `HataAutoplay*` | `-HataAutoplay=ch4`；旗的打法照 `Tests/Core/BotsBanner.h`，渡口一开始就下令 |
| `run/doors.json` | `rankDecisions.hatamoto` 等 `{plant}` 能填了再换成 13.1 的那一句 |

### 13.5 占位数据

第四章的敌人、绯垣、跑局、台词都是真的了，脑也都在；`Tests/Data/chapter4/` 里一个占位文件也没有，只留一份说明。`Tests/Core/FieldCh4.h` 是测试用的房间：谁去打谁、谁坐着、谁换了边；每个人都用自己的脑。整章用程序走：`test_ch4_walk.cpp`（1000 趟闯关，每一组都打一遍，绯垣在他的原上打六场），胜率看 `test_ch4_groups.cpp` 和 `test_ch4_pacing.cpp`。引擎接好 13.4 以后：

```
-HataAutoplay=ch4 -HataAutoplayFast -HataSeed=1
```

真文件放进 `Content/Data`，同名的占位文件就整个不算了，所以第一次提交先照抄占位的那一份，再改（11.2）。测试里用 `Chapter4.h`：`Placeholder4("run/chapter4.json")`、`Four()`。

**并入的次序。** `enemies/chapter4.json` 和 `bosses/chapter4.json` 先，`run/chapter4.json` 在后，`run/boons_hatamoto.json` 再后（同 12.5）。次序不能换：有了 `run/chapter4.json` 而没有前两个，它写的 `enemy_monk` 就没有人认得，整份跑局数据载不进来，编辑器里的游戏**连第一章也开不了**。

### 13.6 文件归属（第四章）

每个文件只有一个主人。别人的文件要改，写进报告。没有写的照 12.6。

| 包 | 独占 |
|---|---|
| W0 旗与接口 | `Banner.cpp`、`EnemyAllies.cpp`、`Encounter.*`、`Content/Data/enemies/allies.json`、`Content/Data/combat/`、`test_banner*.cpp`、`test_field*.cpp`、`test_allies.cpp`、`test_drum.cpp`、`test_ch4_*.cpp`、`BotsBanner.h`、`Chapter4.h`、`FieldCh4.h`、`Tests/Data/chapter4/`；做完以后归集成者 |
| W3c 敌人 | `EnemyCh4.cpp`、`Content/Data/enemies/chapter4.json`、`test_ai_ch4.cpp`、`BotsCh4.h` |
| W4c 绯垣 | `BossHigaki.cpp`、`Content/Data/bosses/chapter4.json`、`test_boss_higaki.cpp`、`BotsHigaki.h` |
| W5 恩赐 | `CombatBoons*.cpp`、`Boons.h`、`run/boons_hatamoto.json` 与它们的测试 |
| W2 跑局 | `Content/Data/run/chapter4.json`、`doors.json`、`test_run_chapter4.cpp` |
| W14 剧情 | `Content/Data/narrative/chapter4.json`、`Docs/STORY.md`、`test_narrative_chapter4.cpp` |
| W8c 赤旗 | `room_kit_red.py`、`kits/red.json`、`kits/red.materials.json` 与自己的 `fbx`、贴图；上面 `SM_RoomRed*` 的每一件 |
| W6、W7、W9、W10、W11、W12、W13、W15 | 同 12.6，文件名里的 `ch3` 换成 `ch4` |
| 集成者 | 其余，同 12.6 |

- **可以加自己那一行的共用文件**：`bodies/chapter4.json`（自己的人）、`audio_events.json`（自己的 `mechanicState`、`bodyMaterial`）、`combat/things.json`（自己的 `tag`）、`AiShared.h`（自己的声明）、`Ai.cpp` 和 `Boss.cpp` 里登记脑和机制的那一行。
- 改了 `HataCore` 或它的数据，三遍都必须 PASS：`python3 Tools/QA/compare_replays.py e1e888a --seeds 200`，`… 203d1f9 --chapter 2 --seeds 200`，`… c53bec25 --chapter 3 --seeds 200`（第三章：整个闯关、朔望、钟和冢、存档。原来比的是 a8536613；W15 有意改了剑客的伤害、十来组编队和钟的预算，闯关、存档和钟从此和它不同）。

### 13.7 流程里的第四章

- **打仗以前的话**是场景 `room_before`（夜会破寺）：房间一亮就说，敌人藏着，场子 `Calm`。最后一句不等按键，1.7 秒后被一声枪响打断（`UHataFlow::MeetBefore`、`ShotFalls`），敌人露面，开打。这段话在 `ShotFalls` 里才算说过（`MarkSeen`）：枪响以前退出，哪怕最后一句已经在屏上，下次也从头说；开着暂停时枪不响。跳过的人也听见最后一句和那一枪。
- **说话时谁做什么**在 `HataFlowStaging.cpp` 的一张表里，一句台词 id 对一个函数：替婆婆按住布、勘太裹伤、绯垣靠着旗杆、白旗盖在他身上、两边的兵一齐跪下又站起来、按住柊木的手、接过赤旗。从头跳过的人，最后看到的是同样的人站在同样的地方。改台词 id 的人要一起改这张表。
- **摆给镜头看的身体**：`AHataArena::Stage(id, state, 在哪)`、`Unstage`，只换画面，规则里他还在原处；`state` 写在 `bodies` 的 `states` 里（`squats` `at_pole` `gone` `stands_by` `tends` `binds` `gives`）。绯垣倒下以后军旗由 `RaiseTheirBanner` 立回去，勘太把它卷起来时 `TakeTheirBanner`。两边的兵是十二个 `AHataRoomPerson`，不算在「至多七个身体」里，他们不打。
- **左吉的白旗只有一面**：地图里靠着的那面（`SM_SakichiBanner_A`，破寺门口）就是他背上的那面。两人说话时它靠在柱子上，枪响起归他，打完他回头又看见它，话说完镜头一切他已经背上了（`UHataFlow::LeansHisBanner`、`AHataArena::HasHisBanner`：没有旗的时候 `canPlant` 是假）。军旗原上他把它盖在绯垣身上，从那句起背上就没有了。
- **绯垣靠着的旗杆上挂着旗**：布由特效那边画（`AHataFxDirector::FollowField`），递旗那句（`LiftField`）起就没了。他坐着的时候轮到左吉说话，镜头不从他肩后拍，那样只看得见布，改在旗的这一侧拍左吉的脸。
- **四个赤甲兵在快死的绯垣跟前摘了笠**（`AHataFighter::BareHead`，藏掉名字带 `Hat_` 的那件）。
- **镜头**：坐着的人身边站着一圈人时（`FSubject::bLow`），镜头放低、放平，不切掉站着的人的头，并补一点光。跟倒下的人说话（没有名字的身体，`TalkThing`），他的每一句都回到他身上，不只是头一句。`RedCurtain` 的布没有碰撞，但看不穿，镜头当它是墙。
- **渡口**在 `HataFlowFerry.cpp`：六个等船的人和岸边的两个不是打仗的身体，令下以后那两个才交给场子。「谁留下」跟着规则的 `asks` 亮，不等 `encounter_order` 说完；按下去以后（`EKind::Ordered`）没说的话里只留左吉自己的。船、船上的人和篙从地图里认出来（网格名带 `FerryBoat`、`BambooSpear`），开走以后不再出现。
- **一段必说的话（`beat`）说完，这间房就没有别的话了**，哪怕它刚立的旗标让同一个人又有了新的一句：不然他下一口气就说出来，或者退出再进时说。
- **自动玩**：`-HataAutoplay=ch4`，`-HataAutoplayFerry=stay|leave` 指定渡口怎么走，不写就按种子轮流；`save_ch4`、`ferry_ch4` 同前几章。流程检查的第四部分在 `HataFlowCheckFourth.cpp`：`-HataFlowCheck -HataFlowCheckFourth`，只看一段加 `-HataFlowCheckOnly=camp|red|ferry|tent|meeting|rooms|view|field|again`（`view` 查锁定：往哪边拨就换到哪边的人，放开锁定以后镜头不自己转），要图加 `-HataFlowCheckPictures`。

## 14. 第八轮：第五章的接口（W0）

设计在 `DESIGN.md` 1.6、2.6–2.8、3.6、3.7、4.4、5.4、5.6、7，故事在 `STORY.md` 第五章和第 8 节；这里只写名字、接口、文件和归属。第 11–13 节照旧有效，写法也相同：注释里的 `[W4d]` 这类标记 = 已声明、会读入和检查，**还没有作用**，由方括号里的包填，填好就删掉标记。数字以 `DESIGN.md` 的表为准，表和数据由 `validate_design.py` 对。

**包**：严景 W4d，恩赐 W5，跑局数据 W2，剧情 W14，天守构件 W8d（K4），人物与武器 W6，动画 W7，房间 W9 / W10，引擎流程 W11，界面 W12，声音与效果 W13，数值 W15。**军令、名单、点卯、躺着的人、近习的脑、严景那五段要靠的规则、结局的步子和首通的记录都归 W0**，写在 `HataCore`，引擎照 14.4 接。严景自己的脑归 W4d。

### 14.1 冻结的名字

此后不改名。要加新的，写进自己的报告。

**敌人**（第五章没有新的一种；`Content/Data/enemies/chapter5.json`）

| id | 身体 / 姿势 | 招 | 说明 |
|---|---|---|---|
| `enemy_attendant` 近习，原型 `attendant` | `attendant` / `charger` | `move_attendant_cut`、`move_attendant_rush`、`move_attendant_guard` | 只跟着严景来，进不了编队。脑在 `EnemyCh5.cpp`，平时只出 `cut`，听令才出另外两招 |
| `enemy_monk` 薙刀僧 | 不变 | 加 `move_monk_muster` | 写在 `enemies/chapter5.json` 的 `"later"` 里（14.2），第四章的僧一刻不变。跑局里仍是 `enemy_monk`，不另算一种 |

**他的人**（`enemies/allies.json`，写法同第 13 节那三个，九个人数字一样，只差名字和长相）：名单次序 `ally_toothless` 豁牙、`ally_yahei` 弥平、`ally_saburota` 三郎太、`ally_matsukichi` 松吉、`ally_choshichi` 长七、`ally_genkichi` 源吉、`ally_sahei` 佐平、`ally_tomekichi` 留吉、`ally_kogo` 小吾。后两个要 `flag_ch4_boat_full`。另有 `ally_newcomer` 城外来的人：不在名单上，只在严景第四段人不够时补进来，倒下了不记名字。招 `move_ally_thrust`、`move_ally_shield`。**谁都答得了三道令**：来突击还是来护卫看的是令，不是人（三郎太来突击时不举竹束）。

**左吉的招**（`combat/player_moves.json`）：`move_player_order_volley`、`move_player_order_charge`、`move_player_order_shield`，都是 20/1/5，不伤人，走得动。

**三道令**：`OrderKind::Volley` / `Charge` / `Shield`；写成字时 `volley`、`charge`、`shield`（事件的 `id`、台词的 `order`、声音的行名都用它）。

**Boss**（`bosses/chapter5.json`）：`boss_genkei` 黑汐严景，姿势第一段 `spear`，第二段起 `katana`。

| 段 | 机制 | 这一段的招 | `tuning`（数在 4.4 的表里） |
|---|---|---|---|
| 一 | `genkei_brace` | `move_genkei_brace`、`move_genkei_thrust_1` 接 `_2` 接 `_3`、`move_genkei_charge`、`move_genkei_stuck`（卡枪，职责 `stuck`） | `brace_turn` 120，`open_brace` 30，`open_thrust` 60，`open_charge` 90 |
| 二 | `genkei_read` | `move_genkei_cut_1` 接 `_2` 接 `_3` 接 `_4`、`move_genkei_answer` | `read_window` 120，`read_posture` 35 |
| 三 | `genkei_banner` | `move_genkei_plant`、四连 | `circle` 5，`circle_step` 1，`circle_regen` 28，`circle_posture` 0.15，`pole_hits` 3，`pole_ticks` 90，`stands_ticks` 300，`plants_again` 240，`lure_ticks` 90，`rise_after` 900，`rise_share` 0.4，`rise_step` 0.2 |
| 四 | `genkei_order` | `move_genkei_volley`、`move_genkei_rush`、`move_genkei_guard`、四连 | `beaten_ticks` 120，`slow_ticks` 51，`listens_ticks` 60，`order_rise` 540，`hides` 2，`comes_himself` 2 |
| 五 | `genkei_alone` | `move_genkei_five_cut`、`move_genkei_five_fall`、`move_genkei_five_sweep`、`move_genkei_five_seize` | `question_every` 60，`answered_ticks` 150，`last_recovery` 54，`asks_ticks` 300 |
| 每一段 | — | — | `learn_ticks` 600，`worn_share` 0.8，`volley_share` 0.6，`watch_turn` 900 |

`summon`：`{"enemyId": "enemy_attendant", "count": 2, "state": "genkei_men"}`。

**`mechanicState`**（动画、效果、声音照这个接；写成字面量；每一个都要在 `SourceAudio/audio_events.json` 有一行）

| 值 | 谁 | 什么时候 | 剪辑 |
|---|---|---|---|
| `monk_muster` | 薙刀僧 | 点卯起手第 0 刻：展开名册念名，拍子木一声一声。90 刻里挨满 20 架势就断 | `monk_muster` |
| `monk_named` | 薙刀僧 | 念完，有人站起来；收招 40 刻，这是空档 | — |
| `man_lies` | 躺着还能起来的人 | 从躺下到咽气的 300 刻（近习 640 刻）：胸口起伏，手指还在动。**规则设**（`CombatWorld::Lies`，14.2） | `<姿势>_death_*` 停在末一格 |
| `man_answers` | 被点到的人 | 站起来的 40 刻，这时候打不着他，他也不出手。规则设 | `down_rise` |
| `attendant_rush` | 近习 | 听令冲锋：起手第 0 刻踏地两声，到收招为止 | `attendant_rush` |
| `attendant_guard` | 近习 | 听令举竹束，盾落地一声，300 刻 | `bundle_plant` |
| `attendant_listens` | 近习 | 听见自己人被叫到名字：停手 60 刻，枪头放低 | — |
| `attendant_goes` | 近习 | 五段开头被打发走：走到近的那扇侧门口站着，不再打 | — |
| `ally_comes` | 奉令的人 | 从左吉身后跑进场，到各就各位为止 | `run` |
| `ally_holds` | 奉令突击的人 | 抱住一个敌人，先拉开 3 米，再缠着 | `spear_guard` 类，双手横推 |
| `ally_shield` | 奉令护卫的人 | 同第 13 节：竹束立在身前跟着走 | `bundle_plant` |
| `ally_goes` | 奉令的人 | 令到时了，退出场外 | `run` |
| `ally_falls` | 奉令的人 | 倒下那一刻，引擎设 | `<姿势>_death_front` |
| `genkei_brace` | 严景 | 枪柄顿地第 0 刻起，到收架为止。30 刻后开始返还 | `genkei_brace` |
| `genkei_charge` | 严景 | 冲锋起手第 0 刻到收招 | `genkei_charge` |
| `genkei_open` | 严景 | 空档：收架 30，三连刺后 60，冲锋被架 90 | — |
| `genkei_stuck` | 严景 | 枪扎进柱子，165 刻 | `genkei_thrust_3` 末格 |
| `genkei_draw` | 严景 | 二段开头：枪搁下，抽刀 | `genkei_draw` |
| `genkei_reads` | 严景 | 你连着用了两下一样的：刀尖偏过来等第三下。换招或停过 120 刻就收掉 | — |
| `genkei_read` | 严景 | 第三下被弹，反手起手第 0 刻 | `genkei_answer` |
| `genkei_men` | 严景 | 三段开头：两名近习进场（`summon.state`） | — |
| `genkei_banner` | 严景 | 黑旗插下那一刻起，到倒下或被盖掉为止 | `genkei_plant` |
| `genkei_calls` | 严景 | 旗没有倒，躺着的近习站起来 | `genkei_name` |
| `genkei_pole` | 严景 | 旗被砍倒或盖掉，愣 90 刻 | — |
| `genkei_order_volley` | 严景 | 军令起手 90 刻：左手平举，窗外三点火绳亮 | `genkei_volley` |
| `genkei_order_charge` | 严景 | 军令起手 90 刻：刀尖前指，近习踏地两声 | `genkei_rush` |
| `genkei_order_shield` | 严景 | 军令起手 90 刻：收刀横臂，盾落地一声 | `genkei_guard` |
| `genkei_beaten` | 严景 | 令被克中，愣 120 刻；慢答案 51 刻也是它 | — |
| `genkei_flank` | 严景 | 同一根柱子后头躲过一次：派近习绕柱。齐射打到一半起，到打完为止，也是它 | — |
| `genkei_alone` | 严景 | 五段开头：收旗、收令、叫近习退下，此后每两串之间都是它 | — |
| `genkei_five_cut` `_fall` `_sweep` `_seize` | 严景 | 五段每一问起手第 0 刻，四声不同 | `genkei_cut_1` `genkei_fall` `genkei_sweep` `genkei_seize` |
| `genkei_answered` | 严景 | 四问全答对，愣 150 刻 | — |
| `genkei_asks` | 严景 | 去过无名冢才有：第一串之后多一问，刀停 300 刻，只此一次 | — |
| `last_words` | 严景 | 打完坐下（引擎设，同玄斋） | `genkei_sit` |

**剪辑**（7.3，第五章这一批）：左吉 `order_volley` `order_charge` `order_guard`（各 20 刻，只动上身，腿归走路）；`monk_muster`（90 + 1 + 40 刻）；`attendant_rush`；`down_rise`（40 刻，从 `<姿势>_death_front` 的末格起身）；严景 20 段照 7.3；阿铃 `alin_write` 已有。

**采配的姿势**：不另做一套。采配 `SM_Saihai_A` 平时斜插在腰后，三段令的剪辑里换到左手举起，第 20 刻落下，再插回去；右手的刀不离手。**身份是大将而且这一章有令时才带着**（`def.canOrder`）。

**身体**（`bodies/chapter5.json`；说话人的名字与台词一字不差）

| id | 是谁 | 姿势 |
|---|---|---|
| `attendant` | 近习：冲阵武者换衣色，深蓝肩衣，没有家纹 | `charger` |
| `genkei_keep` | 严景在天守里的样子，说话和打都是它：`insteadOf` `genkei`，`inRooms` `room_ch5_tenshu`（不写 `names`：说话人的名字由 `genkei` 那一条认，再换成这一具）；脸同 `genkei` | `spear`，抽刀以后 `katana` |
| `ally_matsukichi` `ally_choshichi` `ally_genkichi` `ally_sahei` `ally_tomekichi` `ally_kogo` | 名单上后六个，`names` 各写自己的名字。留吉左手使枪（镜像） | `spear` |
| `ally_newcomer` | 城外来的人，没有名字，不写 `names`；长相随便借一个 | `spear` |
| `gate_keeper` | 大手门里问口令的守门人，`names` 守门人 | `stand` |
| `wounded_a` `wounded_b` `wounded_c` | 米藏的伤兵，`names` 伤兵；四张脸不够就 `ferry_folk*` 换着用 | `squat`、`slouch`、`stand` |
| `keep_guard` | 近习之间倒下的那一个，报得出名字：不放标记，敌人自己的身体 | — |

已有的照旧：`town_child` 城下的孩子、`peddler` 行商、`alin` / `alin_ledger` 阿铃、`toothless` 豁牙、`lean_soldier` 瘦子、据点里的人。同一个人两具身体时脸和衣服要一样（13.1）。剧情还要别人，写进自己的报告，在 `bodies/chapter5.json` 加一行。

**武器和旗**（支点与朝向同 13.1，米）

| 网格 | 总长 | 前端 / 后端 | 握处半径 | 另外 |
|---|---|---|---|---|
| `SM_GenkeiSpear_A` 严景的枪 | 3.20 | 1.80 / −1.40 | 0.0175，左手在支点后 0.70 | 素槍，黑漆柄，银色石突（顿地的就是它）；插座 `Tip`、`Butt` |
| `SM_GenkeiBanner_A` 黑旗，立着 | 2.70 出地面 | 支点在地面，入地 0.25 | 旗杆 0.016 | 布 0.55 × 1.60，全黑，近看是写满又涂掉的字；尺寸和左吉的旗一样，影子分得清是方的 |
| `SM_GenkeiBannerDown_A` 倒了的黑旗 | 2.95 | 支点在插的那一点，倒向 +X | 同上 | — |
| `SM_NameRoll_A` 名册 | 展开 0.60 | 支点在左手 | 0.012 | 僧点卯时左手展开；上面的字看不清 |
| `SM_Clapper_A` 拍子木 | 0.24 | 支点在右手 | 0.014 | 两根，绳连着 |

`SM_Saihai_A`、`SM_BambooBundle_A`、`SM_Katana_A`、`SM_Brush_A`、`SM_LedgerBook_A` 已有。

**东西**（`combat/things.json`，`Cover` 标记的 `Id`）：`pillar` 天守的粗柱（`Order` 0，打不坏，**枪扎得进去**：规则只认这个 `tag`）。网格 `SM_RoomKeepGreatPost_C`，直径 1.0 米、高 4.5 米，W8d 做（现有的 `_A` 直径 0.6，挡不住一个人），做好自己在 `things.json` 加一行；以前用 `_A` 放大 1.6 倍顶着。`shelf` `cabinet` `bamboo` `stone` `cart` 已有。

**世界事件**（`WorldEventKind`，W0 新加的；引擎、声音、画面都听它们）

| 事件 | `who` / `thing` / `at` / `id` |
|---|---|
| `OrderGiven` | 他 / 叫到几个人 / 他站的地方 / 哪道令。齐射的三发铳响在这以后 30 刻（`volley.after`），也就是按下以后 50 刻 |
| `ManComes` | 他 / 第几个 / 从哪儿进来 / 人的 id。齐射不报这个 |
| `ManGoes`、`ManRetires` | 人的身体（齐射的人没有身体，不报）/ 第几个 / 在哪儿 / 人的 id。`ManRetires` 是惜兵：本来要倒，自己退下了，随后**没有** `ManGoes` |
| `OrderWasted` | 他 / −1 / 下令的地方 / 哪道令 |
| `Named` | 被点到的人 / −1 / 在哪儿 / 他的 id；40 刻以后是原有的 `Raised` |
| `Expired` | 因为有人会点卯才躺着、这一刻真的死了的人 / −1 / 在哪儿 / 他的 id。他倒下那一刻已经报过 `Killed` 和 `WentDown`。当场就死的人不报这个，被 `FallTogether` 带走的不报，凭自己的 `downTicks` 躺着的（近习，和第三、四章那几种人）也不报：前几章的事件一个不多。这些人看 `phase` |
| `KeysRead` | 严景 / 出手的人 / 出手的人站的地方 / 那一套的头一招 |
| `Caught` | 枪扎住的人 / 哪根柱子 / 扎在哪儿 / 柱子的 `tag` |

**恩赐**（`run/boons_taisho.json`，`minRank` 都是 `taisho`，都写 `"fromChapterId": "ch5"`，流派都是 `军配`）。行为名按这个次序加在 `CombatBoons.cpp` 清单的末尾：

| 恩赐 | `behaviour` | 靠哪儿做 |
|---|---|---|
| `boon_long_drum` 长鼓 | `order_long` | `def.orders.charge.ticks` |
| `boon_double_shield` 叠盾 | `order_shields` | `def.orders.shield.hits`、`.ticks`；还令听 `ManGoes`（走的人 `coverHits` 还没到 0），用 `Reinforce` 加一次，首领在场时只有 `hits` |
| `boon_second_rank` 二列 | `order_second` | `def.orders.volley.again`（40 刻后再来一轮）、`.againShare`（0.5） |
| `boon_called_name` 应名 | `order_answer` | 事件 `OrderGiven` |
| `boon_spare_men` 惜兵 | `order_spare` | `def.orders.spares`（挨到致命一击就退下，报 `ManRetires`，不报 `AllyFell`）；人在场时他挨打 ×0.75，首领在场时 ×0.9 |
| `boon_walk_alone` 独行 | `order_alone` | `CombatWorld::OrdersGiven(他)` 是 0，而且 `baton.left` 到了本章的上限（首领在场时不问）；出门次数 +1 由 `RunDirector` 做，已经认得这个名字 |

**标记**：剧情 `flag_ch5_one_banner`（`room_ch5_two_armies`）`flag_ch5_alin_trace`（`room_ch5_ledger_ruin`）`flag_ch5_pages_seen`（`room_ch5_torn_pages`）；代码写的 `flag_ch5_cleared`（严景倒下）、`flag_name_whole`（最后一笔写下）、`flag_game_ended`（结局最后一步演完，首通记录同一刻合上）；教学 `flag_lesson_order`；目标 `flag_ch5_goal`。要问的旧标记：`flag_ch4_boat_full`（名单九人还是七人）、`flag_ch3_mound_son`（五段多一问）。只有台词自己设、自己问的归 W14，写在 `STORY.md`。这一章没有线索，也没有隐藏房。

**房间**（14 间，加尾声一间；地图 `/Game/Hata/Maps/Ch5/L_ch5_<名>`）和它必须有的标记。所有房间照通用约定（一个起点、三扇门、一个领奖处、六个以上敌人出生点）：

| id | 名 | `ground` | 必须有的 `Point`、`Cover` |
|---|---|---|---|
| `room_ch5_two_armies` | 两军一旗 | lane cover | `Cover` ≥3；中央一块 9 米宽的平地；`roster` 0–8：九个人站的地方，靠起点那一侧，`Order` 就是名单次序（`flag_ch4_boat_full` 没有立，7、8 空着） |
| `room_ch5_shut_town` | 空城下 | lane cover hide | `hide` 0–2，`Cover` ≥3 |
| `room_ch5_bridge_assault` | 强攻町桥 | lane cover | `Cover` ≥3，都在两头，桥面上一样也没有；桥面宽 ≥4 米：两面竹束并排刚好堵住 |
| `room_ch5_castle_gate` | 大手门 | lane cover | `drum` 0（门后），`Cover` ≥3 |
| `room_ch5_wounded_store` | 米藏伤兵 | — | `Npc` 伤兵 ×3 |
| `room_ch5_stone_steps` | 石垣坂道 | lane | 坡 ≤12°，不许有台阶 |
| `room_ch5_drum_tower` | 鼓楼 | cover | `drum` 0，`Cover` ≥3 |
| `room_ch5_armoury` | 武具藏 | — | — |
| `room_ch5_ledger_ruin` | 账所残屋 | hide | `hide` 0–2；`Look` 一处：柱上最后一行字 |
| `room_ch5_inner_bailey` | 本丸 | lane cover | `Cover` ≥4 |
| `room_ch5_stair_hall` | 大阶 | cover | 见下「两层」；`stair` 0–3，`Cover` ≥3（上层至少一处） |
| `room_ch5_guard_floor` | 近习之间 | lane cover | `Cover` ≥3 |
| `room_ch5_torn_pages` | 天守底层 | hide | `hide` 0–2；没有一处明火 |
| `room_ch5_tenshu` | 天守内阵 | — | 见下「内阵」 |
| `room_ch5_home` | 葛叶村（尾声，不进 `chapters`） | — | `PlayerStart`、`Npc` 阿铃、`Door` 0、`bowl` 0（两只碗）；没有敌人出生点、没有领奖处 |

- **内阵**（`room_ch5_tenshu`，直径 22 米）。四根粗柱：`Cover`，`Id` `pillar`，`Order` 0，`Radius` 0.5，在离中心 5.5–6.5 米的四个斜角上，柱与墙之间 ≥3 米、柱与柱之间 ≥7 米，严景的冲锋过得去。齐射的窗：`window` 0–2，一面墙上三扇，相隔 ≥4 米，朝向 = 往里打的方向，窗外要看得见一点火绳。黑旗：`plant` 0–2，两两相隔 ≥7 米，离墙 ≥4 米，离柱 ≥2 米；中央 9 米没有东西，左吉的旗要能插进重叠处。近习：`attendant` 0–1，两侧门口。结局写字：`desk` 0（案，阿铃的 `Npc` 在它对面）。天色五级：光由段数定，一段亮一级，名字 `dawn_1` 至 `dawn_5`，写在这间房的 `light` 里（W9）。
- **两层**（`room_ch5_stair_hall`）。上下两层相差不超过 1.2 米，只有两道台阶，宽 ≥2.6 米、坡 ≤30°：`stair` 0 / 1 是第一道的下端和上端，2 / 3 是第二道的。核心只有平面，**高低它不知道**：台沿上要有 0.9 米的栏杆（挡人，不挡箭），近身的刀隔着栏杆照样算打中，所以两层之间不留能站着互砍的窄处；`EnemySpawn` 偶数在下层，奇数在上层。
- **天色怎么叫**（引擎侧读这一条）。`HataRoomActors.h`：`AHataRoomDawn::Show(World, 级, 秒 = 2.5)`，1 是 `dawn_1`。知道现在是第几段的人叫它，换段的那一刻叫一次就行，每一刻都叫也不要紧：已经到了、或者正往那儿去的那一级不会重来；写大了就是末一级；`秒` 写 0 立刻变，给半路打开的房间用。没有 `dawn_*` 的房间里什么也不做。天、月亮或太阳、雾、曝光、白平衡、灯火一起滑过去；太阳换了地方，先暗下去，到了新地方再亮，影子不会扫过屋子。开局就是 `dawn_1`，不用叫。写字时照到案上的太阳可以写成 `dawn_6`，结局由剧情那边叫。控制台 `hata.RoomDawn 3`，`hata.RoomDawn 3 0`。
- **栏杆**：房间文件里写 `"rail": true`，部件带 `HataCover` 标签：箭、铳、焙烙罐穿过去，人和插着的枪停下来。它不是 `Cover` 也不是 `Post`，离每一处 `Cover` 至少 0.6 米。
- **新的 `Point` 用途六种**：`roster`、`stair`、`window`、`attendant`、`desk`、`bowl`。`plant` 从第四章起已有。
- **奉令的人要有地方进来**：从左吉身后 5 米跑上来，引擎挪到最近走得到的地方；所以每间有打斗的房，`PlayerStart` 周围 6 米不要堆满。

**门上、屏上的字**

| 哪儿 | 字 |
|---|---|
| 章名 | 过去账 |
| Boss 房 `healsText` | 伤都扎上了 |
| Boss 房的门，头一回打过以前（`ChapterDef::lastDoor`，写在 `run/chapter5.json`；这一章没有晋升，不写就会错成「再战」） | 最后一道门 |
| 教学条 `flag_lesson_order` | `{volley}` 齐射，打停冲过来的；`{charge}` 突击，把人拉开；`{shield}` 护卫，替你挡弹。令有数，叫一回少一回（用字归 W12） |
| 三道令的名字 | 齐射、突击、护卫 |
| 被叫到的人 | 只写名字，用、隔开，屏幕左下 |
| 倒下的人 | 只写名字，一行 |

**房间里的话**（`LineDef::scene` 新加的）

| 场景 | 什么时候问 | 等不等按键 |
|---|---|---|
| `order_given` | `OrderGiven`：他叫人。台词可以写 `"order": "volley"`、`"man": "ally_yahei"`（被叫到的里面有他才说） | 不等 |
| `order_answer` | `ManComes`，一道令问一次：来的人应一声。`man` 必须写 | 不等 |
| `order_wasted` | `OrderWasted` | 不等 |
| `order_none` | 按了令而一次也不剩 | 不等 |
| `order_fallen` | `AllyFell`，他是奉令来的：`man` | 不等 |
| `boss_reads` | 严景第一次读出三下一样的（`KeysRead`，这一趟头一回）：「一样的三下」 | 不等 |
| `boss_asks` | `genkei_asks` 那 300 刻 | 不等 |
| `boss_orders` | `genkei_order_volley` / `_charge` / `_shield` 起手第 0 刻，`OrderTalk{哪道令, {}}`：他不叫名字 | 不等 |
| `boss_listens` | `attendant_listens` 起手第 0 刻，左吉一道令只问一回，不管几个人停手；`order` 是严景已经下了、还没有人去办的那一道，没有就是 `None`。台词可以写 `"order": "any"` | 不等 |
| `ending_names` `ending_stroke` `ending_river` `ending_home` `ending_ship` | 结局五步（14.2），一步一个场景；`write_` 写得了字 | 等 |

已有的照用：`room_before`（`feat/ch4-flow` 加的：开打以前，敌阵站着不动，等他说完——两军一旗就靠它），`boss_phase` 写 `phase` 1–4 是每段末他解释的那一条道理，`boss_defeat` 是结局第 1 步，据点照旧 `hub`。

**台词的条件，新加三个**：`order`（上面三个字之一，只在 `order_*`）、`man`（名单上的 id）、`minFalls` / `maxFalls`（那个人一共倒下过几回，跨趟累计，要和 `man` 一起写；据点里关于他的话随次数变短就用它）。

**结局以后不在渡口的人**：`story` 里的 `"gone": {"标记": ["说话的人", …]}`（`LeaveOutTheGone`、`IsGone`，`Narrative.h`）。标记是 `flag_boat_left`，由 `EndingDone(River)` 立；`flag_game_ended` 要等看完船才立。

**写字**（`story/strokes.json`）：`write_ch5_names`（一户一户的名字，孙七、与市、严景在里头）、`write_ch5_last_stroke`（吉的末一横，满的那个「吉」另画，`STORY.md` 第 10 节）。

**结局的步子**（`EndingStep`，存档里写成字）：`names`（内阵，写名字，第 8 节 2–5）→ `stroke`（内阵，最后一笔，6）→ `river`（据点，寂舟，7）→ `home`（`room_ch5_home`，8）→ `ship`（据点地图，看船，9）→ `told`。

### 14.2 规则

`Source/HataCore` 里已经全部生效；数在 `DESIGN.md` 2.6、3.2、3.7、4.4。没有拿采配、没有会点卯的人、没有写 `caughtBy` 或 `reading` 的世界，一步也不多算，前四章逐刻不变。

**军令**（`Orders.cpp`，声明在 `Combat.h`；`test_orders.cpp`、`test_orders_enemies.cpp`）
- **数**都在 `combat/player_moves.json` 旗本那一套 `higher` 的 `orders` 里（`OrdersDef`）：只有大将有，只从第五章起。`HeroFor`（`Run.h`）把血、旗、令一次问完，**引擎不再自己叫 `ApplyKit`**。大将回第四章打，手里没有采配。
- **键**：`Submit(他, {CommandKind::Order, 朝哪儿, {}, 哪道令})`，**一次按下交一次**，不是按着每刻都交。忙着的时候最多等 9 刻（`kInputBufferTicks`），和别的键一样，可是不占别的命令的位置。
- **下令是一招**：`move_player_order_*`，20/1/5，走得动（半速），不伤人。起手里挨了没弹开、没闪开的，取消，次数不动。`Active` 第 0 刻才算下了：`left` −1，按名单次序叫人，`OrderGiven`。一道没完不能下另一道（护卫、突击最长约 8 秒，齐射半秒）。
- **看**（都是 `const`）：`Orders()` 给出 `Baton`，`left` 还剩几道，`men` 名单上还等着的人（下一个在前），`kind` 正在进行的，`sent` 被叫到的人，`last` / `lastAt` 最近一道；`WhyNot(他, 哪道)`：`Spent` 一道也不剩，`NoMen` 没有人了，`UnderWay` 上一道没完，`Away` 收起来了，`NoFoe` 对面没有人（一个站着的、躺着还叫得起来的都没有：歇脚处、铺子、已经安静的房间），按了不花次数，起手里最后一个人倒了也不花；`OrderOf(身体)` 这个人的差事，没有就是空。
- **齐射**：`OrderGiven` 后 30 刻（按下后 50 刻），从左吉下令时站的地方、朝他那时瞄的方向 ±35°、16 米，最近的几个各中一发，几个人就几发；看不见的、躺着的不打。掩体和敌人的竹束替后面的人挨，去 1 撑（`PropHit`）。打中的停手，冲锋的也停；有霸体的照旧。严景挨齐射另算：`Fighter::volleyTaken`（他是 `volley_share` 0.6，别人都是 1）乘在伤害和架势上，小于 1 的人也不停手。没有人在路上，不会误伤。
- **突击**：`ManComes` 两次，引擎把人加进来。他先找左吉瞄着的那一侧、离左吉近的；首领、看不见的、别人已经缠住的不要。摸到了就拉：60 刻里拉开 3 米，朝离他同伴远的那边，撞墙就换个方向；此后那人走得只剩四成快，认缠他的人，不认左吉，不占名额，每 60 刻挨 10 架势，不踉跄。从第一次缠住起一共 420 刻，那人倒了，剩下的工夫去缠下一个。60 刻找不到、300 刻追不上，就回去。
- **护卫**：两个人在左吉前面两侧，各举一面竹束，跟着他走；左吉朝哪儿，竹束就挡哪儿，他转身他们绕过去（`PlaceBefore`）。箭、弹、射道由竹束这个掩体挡；近身的刀由 `AtTheMen` 挡：正面来的、不是不可挡、不是冲锋，去 1 撑，他和举束的人都不掉血。**左吉自己弹开、闪开的归他自己**：弹开的那一挥到此为止，不去撑，弹刀该有的都有；闪过去的，刀接着砍向竹束。竹束 2 撑，没了人就回去。站好以后 300 刻。
- **奉令的人会倒**：90 血。冲锋撞上，一次倒一个；不可挡的砍在竹束上，举的人倒。倒下的不回名单，进 `fallen`，报 `AllyFell`。没倒的回到名单末尾。`spares`（惜兵）真时，要倒的那一下改成退下。
- **白费**（`OrderWasted`）：齐射没打中人；突击没缠到人；护卫两个人都在挡下第一样东西以前就倒了。站满了时间不算白费。
- **随机数一个也不抽**：下不下令，敌人的骰子都不变。
- **令的身体脑子管不着去处**：拉、绕、退场的步子是 `Obey()` 直接写在 `desiredVelocity` 上的，`ThinkEnemy` 照旧每刻叫；`ally_hold`、`ally_shield` 两种脑见到 `f.ordered` 就只做令要的事。

**令在一趟里**（`RunOrders.cpp`、`ChapterDef::orders`；`test_run_orders.cpp`）
- `Begin`：令 5，名单按 `ListOfMen` 从头排，九个或七个。`HandBaton(world, 他)` 在开打时把它交给世界，`KeepOrders(world)` **每一步以后**收回来：下过的已经花了，倒下的已经倒了，中途关掉也一样；同一个人只记一次。
- **只记新的**：`KeepOrders` 每次只扣上次以后多下的令、只记上次以后多倒的人，所以什么时候叫、叫几次都行，`FightWon` 加过的那一道不会被它盖掉。它只认 `HandBaton` 最后交出去的那一个世界（`Baton::book`）；进了下一间房（`Enter`）、开了新的一趟，旧世界里再发生什么都不算。打赢以后屏上该写的是 `RunState::orders`，不是 `Orders()->left`。
- 精英房打赢 +1；休息 +1、先倒的两个回来；进 Boss 房一律是 3；上限 6。独行（`order_alone`）：这一间没下过令，打赢再 +1。
- 倒下的下一趟都回来，`Profile::falls` 记着各人一共倒过几回，`FallsOf(profile, id)` 问。
- `ChapterDef::atOnce` = 4：场上至多四个敌人，多的一人一波，剩三个就来一个；加强的那一个一定在头四个里；号角的第二波也照这个数。

**躺着的人和点卯**（`Muster.cpp`；`test_muster.cpp`）
- 谁的招带 `muster`，他站在场上，他那边的人血空就先 `Phase::Down`：`fellOn` 记倒下那一刻，`lies` 是能躺几刻。会点卯的自己、首领、已经被叫起来过的不算。最后一个会点卯的人倒下，躺着的当步都死，正在起身的也是。
- **活着还是死了，只问一个**：`CombatWorld::Lies(id)`，给出 `man_lies`、`man_answers` 或空。空就是死了、或者站着。`man_lies` 的人不能当尸体收，也不淡出。
- **打倒算在倒下那一刻**：血空的那一下报 `Killed`（`CombatEvent`），同一步报 `WentDown`，打倒的恩赐当场给，只给头一回；被叫起来再倒，`Killed` 再报一次。**淡出和收尸看 `phase` 是不是 `Dead`**，不要挂在 `Killed` 上，这一条对谁都成立。名单上躺着的人真的死了，另外报一次 `Expired`，一人一次，要出一声的挂在它上面；近习凭 `downTicks` 躺着，没有这一声。没有人会点卯的房间里 `Killed` 就是死，没有 `WentDown`，也没有 `Expired`。钱和见过谁跟着房间算，不看这几样。
- **他们在数里**：`Alive()` 是假，`Phase::Down && !out` 是真，所以下一波、安静、目标都该等着他们。核心里这样数的是 `StillCounts(f)`（`Combat.h`）：没有死、没有走。**引擎的 `LivingEnemies()` 现在不是这样数的**，它只数站着的，`NextWave` 问的又是它：不改，躺下一个，下一波就进来了。见 14.4 的 `HataArena.cpp`。
- 念到第 90 刻，`range` 里最近倒下的一个 `Named`，40 刻后 `Raised`，带 `share` 的血。再倒就是死。起手里 `readFor` 满 `breaks` 就断；`drummed`（他听得见鼓，由 `Attend` 设）时断不了；左吉的旗压住鼓，`drummed` 就是假。
- 谁会点卯，每一步现问，不是进场时记下的：进场以后才换上带 `muster` 的 def 也算（`caughtBy` 同样）。
- **第五章才会**：招写在 `enemies/chapter5.json` 的 `later`，`LoadLaterEnemy(json, 原来那个, out)` 读，`LaterFor(content, 全部 later, id, 章)` 给出这一章里的他，空 = 原来那个。第四章和它以前的僧不是同一份数据，自然不变。`LoadEnemy` 不读 `later`。
- 脑（`EnemyCh4.cpp`）：八米内有人躺着、你没有贴着他、鼓没有点到他出手、离上一次念完满 240 刻，而且算得出在那人咽气以前念得完，才念。

**严景脚下的规则**（`GenkeiGround.h`、`Answers.cpp`；`test_ch5_ground.cpp`）。W4d 写脑，这些不用再写：

| 段 | 要的 | 用什么 |
|---|---|---|
| 一 | 架枪返还、转得慢 | `FighterDef::counter`（玄斋、绯垣都用它）、`CommandKind::Brace`、`TurnsAt(def, me, 120)` |
| 一 | 枪扎进柱子 | 招上写 `"caughtBy": "pillar"`：没打中人、枪尖线上有柱子，报 `Caught`，人躲在柱后也打不着；脑收到就 `GetStuck(…, "genkei_stuck")` |
| 二 | 读三下一样的 | `me.reading = {120, 35}`：第三下同一个键（轻、突、重各算一个，同一串里第几下都算同一个键）自动被弹，你 +35 架势，报 `KeysRead`；`SameKeys(你)` 是 1 或 2 时，刀尖该偏过来。他收招、踉跄、破防时不数 |
| 三 | 黑旗 | `BlackBannerNow(tuning, 连着几次没人理)` 给出圈多大、站起来几成血；`PlantBlack` 立起来（它就是第四章的军旗那一样东西，3 撑，圈里架势每秒回 28）；砍倒 `FieldFallen`，旗和旗碰上 `BannersMeet()`：两边都不给好处；旗不替他挡什么，圈里照样打得疼 |
| 三 | 近习躺着、起来 | `downTicks` 640：`CallMen(…, 600, share)`，叫几次都行；`MenWhoStand`、`MenWhoLie` |
| 四 | 三令 | `TellMen(…, Charge / Shield)` 近习照做；齐射是他自己的招和射道；`OrdersCross(world, 他的令, 从哪一刻起)`：`Beaten` = 你下的克他。那一刻你先前下的一道还没完，也拿它比；已经完了的不算 |
| 四 | 同一根柱子后面躲第二次 | `ShelterFrom(world, 你, 射道的起点)`：挡着你的那样东西的编号，没有就是 0，谁举着的竹束不算。记下来，第二次还是它，就 `SendRound(world, def, 他, 编号, 多少刻)`：站着的近习一边一个绕过去砍你；你离它 2.5 米以外、时间到、东西没了，就照旧。`TellMen` 和 `HearNames` 比它先。走路没有新的 `mechanicState` |
| 四 | 听见名字停手 | 收到 `OrderGiven` 就 `HearNames(…, 60)`；补到三道：`world.Reinforce(你, 3, "ally_newcomer")`；令用光以后亲手答对一道，`Reinforce(你, 1, …)`，`Orders()->left` 从 0 回到 1，没有单独的事件 |
| 五 | 什么也没有 | `PutEverythingAway`：两边的旗、令、近习都收走，你那边正在进行的令也收，不算白费 |
| 都要 | 头 600 刻只出新的 | `Learns(memory, now, 600)`，`BrainMemory::phaseSince` 由 `ThinkBoss` 记 |
| 五 | 那一问 | `Tuned(def.tuning, "asks_ticks")`：没立 `flag_ch3_mound_son` 的存档，`BossFor` 给出的是 0，脑看到 0 就不问、刀也不停。脑不用读标记 |
| 都要 | 打过的段血 ×0.8 | `BossFor(profile, def, 章)`（`Run.h`）→ `Worn`。`AddBoss`、`ThinkBoss`、血条三处用**同一份**。只有打过的段变短，没打过的还是 192；通关以后又是整的 |

**结局和首通记录**（`Ending.cpp`；`test_ending.cpp`、`test_ch5_walk.cpp`）
- `IsLast(章)` = 打完不升身份的那一章。它的 `DefeatBoss` 头一回：这一趟照常结束，`flag_ch5_cleared` 立起来，可是**记录不合上**，`Profile::ending` = `Names`。再打一遍没有结局，照旧是普通的胜利。
- `EndingOpen(profile)` 真的时候，`Begin` 哪一章都不肯。引擎读完档就问它：`EndingRoom(content, profile)` 去哪间（空 = 据点），`EndingScene(profile.ending)` 演哪一场，演完 `Director().EndingDone(那一步)`，立刻存。中途关掉，回来还是这一步的开头。同一步报两次、报别的步，都不算，返回假。
- `EndingDone(Stroke)` 立 `flag_name_whole`：从这时起存档里的名字是满的那个「吉」。`EndingDone(River)` 立 `flag_boat_left`：从这时起，`gone` 里的人不在渡口了。`EndingDone(Ship)`：`Told`，`flag_game_ended`，**第五章的钟在这一刻合上**，连同上次按键以来的停顿。
- **为什么是这一刻**：主人要的是「一个玩家头一回从头打到尾，用了多少时间」。写名字、过河、回家也是玩，所以算；此后再打哪一章，一秒也不加。
- `FirstClear(content, profile)`：各章的活动时间、趟数、失败次数，合计，`complete`（五章都合上而且结局演完）。隐藏房间和停顿单列，不在合计里。`byProgram`：存档里有 `flag_played_by_program`。`RecordText(record)` 是一行 JSON，`"complete":true` 就是合上的那一份。**不开游戏也读得到**：`python3 Tools/QA/read_record.py Saved/SaveGames/HataSave.json`，逐章和合计，加 `--json` 是同样的一行；它和核心由 `Tests/Data/record` 里的两份档对着（规则变了，`test_ending <那个文件夹>` 重写）。
- **钟在结局里照走**：`ChapterInProgress(content, profile)` 在结局演完以前一直给出 `ch5`，演完给出空。
- 再听一遍：各章开头看 `flag_ch1_cleared` 之类就行，条件都是旧的，没有新东西。

**存档**多两样，都只在有的时候才写，第一至四章的档一个字节也不变：`falls`（`[{"man", "count"}]`）、`ending`（`names` … `told`）。`run.orders`、`run.fallen`、`roster` 从第一轮起就有。读不懂的 `ending` 整份档不收，走原来「档坏了」那条路。

### 14.3 谁叫谁

一间房从开门到安静，引擎按这个次序：

1. 造左吉：`HeroFor(content, 身体, kits, 身份, 章)`，加上扶一把的血，过 `ApplyBoons`，`Add`；`Director().HandBaton(world, 他)`。
2. 敌人：`LaterFor` 有就用它，没有用原来那个。Boss：`BossFor` 一份，存着，三处都用它。
3. 每一步：脑 → `Submit` → `world.Step()` → 走 `WorldEvents()`。
   - `OrderGiven`：左下角写被叫到的名字（`Orders()->sent`），问 `order_given`（`OrderTalk{kind, 各人的 id}`），喊声，左吉的剪辑已经从招上来。
   - `ManComes`：从 `at` 挪到最近走得到的地方（同一片地、离左吉不超过 8 米；找不到就放在左吉身后 1 米），`AddOrdered(那个人的 FighterDef, thing, 哪儿)`，做身体，用 `allies.json` 里的脑。返回 `kNoFighter` 就算了。第一个来的问一次 `order_answer`。
   - `AllyFell`（他是奉令来的）：**先** `KeepOrders`，再问 `order_fallen`，次数才对。
   - `OrderWasted` 问 `order_wasted`；按了令而 `WhyNot` 是 `Spent`，问 `order_none`；`NoFoe` 什么也不说。
   - `ManGoes`：身体已经 `out`，脑往外走。撞不着、锁不上；淡出，走满 2 秒或看不见了就收掉（世界里的编号留着）。
   - `Named`、`Raised`、`WentDown`：先问 `Lies(id)`，再决定演什么。`Expired`：名单上的这个人真的死了。收尸看 `phase` 是不是 `Dead`，近习没有 `Expired`。
   - `KeysRead`：这一趟头一回问 `boss_reads`。`Caught`：枪尖停在 `at`，木屑。
4. 每一步以后 `Director().KeepOrders(world)`；存档照旧只在进出房间时写，再加一处：**有令下了、有人倒了，就写一次**，不然中途关掉还能退回来。
5. 房间安静时再 `KeepOrders` 一次，**在 `FightWon` 以前**（独行要知道这一间下没下过令）。安静以后 `StepOnce` 还在走，第 4 条照旧叫，不碍事：只记新的。
6. 严景倒下：`DefeatBoss` 照旧。然后不走「胜利的话 → 晋升 → 据点」那一条，走结局：`EndingOpen` 真 → `EndingRoom` → `EndingScene` → `EndingDone` → 存 → 再问 `EndingOpen`。`boss_defeat` 那一段先说，在同一间房里，说完接 `ending_names`。

### 14.4 引擎要接的，一个文件一个文件

`Source/Hatanashi` 一行也没有改。第四章那张表（13.4）没做的先做。

| 文件 | 要做的 |
|---|---|
| `HataData.cpp`、`HataSession.*` | `LoadContent`：`enemies` 里除了 `"enemies"` 再读 `"later"`：先把所有文件的敌人读完，再逐条 `LoadLaterEnemy(json, *FindEnemy(id), out)`（文件次序靠不住时会找不到）。`FindEnemy(id)` 之外加一个按章的：`LaterFor(...)` 有就给它。`BuildPlayer` 换成 `HeroFor`。`LeaveOutUnfinished` 已经会把缺地图的第五章留在外面；`room_ch5_home` 不在 `chapters` 里，也要查它的地图在不在（最后一章问 `hata::EndingRooms()`），不在就整章留着。读完全部叙事文件和各章的 `story` 以后，`GroupByHolder` 以前，叫一次 `hata::LeaveOutTheGone(台词, 各章的 story)`。`LeaveOutStrays` 照旧管 `boons_taisho.json`。存档成功以后，另写一行 `RecordText(FirstClear(...))` 到存档旁边的 `<存档名>.record.json`，写坏了不拦着玩 |
| `HataSession.cpp`（剧情） | 问 `order_*`、`ending_*` 时 `SelectScene` 的 `RunSummary` 要有 `chapterId` = 正在打的章，不然写了 `"chapter": "ch5"` 的一句也找不到 |
| `HataCharacter.*` | 新动作三个 `OrderVolley`、`OrderCharge`、`OrderShield`（1 / 2 / 3，十字键左 / 上 / 右）：按下那一刻交一次，方向 = 瞄准方向（锁定时朝锁定的人）。身份不够、`def.canOrder` 假时不交。`EHataAct`、`EHataUiAct`、键位设置各加三项；第一至四章的提示里不出现 |
| `HataArena.cpp` | `AddOrdered` 那一套（14.3 第 3 条），身体当 `AllyBody` 一类收；`ThinkAll` 给他们的目标照旧来自 `ChooseTarget`；`OrderOf(id)` 有 `whom` 就用它当目标。`out` 的人不进碰撞、不挡弹。敌人数上限按 `atOnce` 已经算在 `Fight` 的波里，引擎不用管。收尸等 `phase` 是 `Dead`：`Killed` 报了、`Lies(id)` 还不空的不收。**`NextWave` 要改一处**：`LivingEnemies() > Wave.whenLeft` 换成数 `hata::StillCounts(F)` 的敌人，不然僧还在，躺下一个就补进来一个，场上会超过 `atOnce`；`Standing()` 和 `Decided()` 已经把躺着的算进去了，不动。其余问 `LivingEnemies() > 0` 的地方也不动：有人躺着，就一定还有一个叫得起他的人站着。第一至四章不变：那几章躺得下的（朔与望、无名冢的人、旗边的兵）都不在波次里。Boss 用 `BossFor` 那一份。`BossDef.summon` 的近习从 `attendant` 点进来；`Points()` 里要有它 |
| `HataFlow*.cpp` | 14.3 第 6 条：`BossFell` 里 `IsLast(章)` 而且 `EndingOpen` 时，不立 `PromotionDue`、`HubTalkDue`；`VictoryDue` 立着，在这里的意思是「他最后的话还没有说完」，说完才放下，中途关掉回来从头说；新的一段 `TellEnding()` 走五步；`StartHub` 和读档以后先问 `EndingOpen`。`room_ch5_home` 单独载入，同据点；没有敌人，走到 `Npc` 或 `bowl` 就算演完。**结局全程 `bPlaying` 是真**，钟才走。`Ship` 演完回标题或据点都行，`flag_game_ended` 已经立了。**一步演完，最后那个画面还要留一会儿**（名字 0.7 秒，一画 1.9，过河 8.5，看船 4.5），这时能按暂停，窗口也会失去焦点：菜单开着，秒数不走，船也不走（`Ends.Stays`，在 `TickEnding` 里数，不用定时器，定时器在菜单后面照样走）。菜单开着的时候不许换地图，流程检查每一帧都看着这一条。**过河、看船两步不照平常的办法给渡口摆人**，只摆 `STORY.md` 第 10 节写的那几个。渡口平常摆人时：`PersonOf` 先问 `HataBodies::Find(说话的人)`，找得到就是他自己；`Initialize` 的 `Known` 里也放进这些整名；`RefreshHub` 跳过 `hata::IsGone(各章的 story, 存档, 位置的名字)` 为真的位置（为什么：`chapter5.pending.md` 第 3 节）。严景的状态一变成 `genkei_men` 就从 `attendant` 点放进 `summon.count` 名近习（第三段；第三段没有来过的，第四段来；这个状态只有一刻）。`boss_orders`、`boss_listens` 照 14.1 的表问 |
| `HataFighterVisual*`、`HataAnim*` | `man_lies`：倒地的末格，胸口起伏；`man_answers`：`down_rise` 40 刻；`ally_*`、`attendant_*`、`genkei_*` 照 14.1 的表。没有剪辑以前 `bodies/chapter5.json` 里借着别的 |
| `HataFx*` | 齐射：`OrderGiven` 后 30 刻，从镜头外三道曳光到每一个挨的人（`CombatEvent::moveId` 是 `move_player_order_volley`）和每一处挨弹的掩体（`PropHit`）；竹束照第二章；黑旗照军旗换网格，圈半径 `Field()->circle`，`BannersMeet()` 真时两边的圈都暗下去；躺着的人身下一层薄的呼吸尘，死了就没有 |
| `HataUi*` | 右下：三道令的键和次数（打的时候 `Orders()->left`，安静以后 `RunState::orders`：打赢多的那一道只在后一个里），`WhyNot` 不是 `None` 的那几道压暗；左下：名字；倒下的一行名字；`flag_lesson_order`；`man_lies` 的人头上不出血条，锁定不上；五段里除了答对以后，严景的架子要看得出是端着的，不然挡下来的刀像是出了错；严景的血条按 `BossFor` 的段画格 |
| `HataFeedback*`、`SourceAudio` | 14.1 `mechanicState` 每个一行；`encounter` 之外新开 `order` 一组：`volley`、`charge`、`shield` 三声喊、`wasted`、`none`、`answer` |
| `HataAutoplay*` | `-HataAutoplay=ch5`；令的打法照 `Tests/Core/BotsOrders.h`（`Career5.h` 里 `Commander` 是整个人）。**每一趟开头给存档立 `flag_played_by_program`**，记录才分得清是人打的；`damage` 和流程检查也立。结局五步也要自己走完。标题上写着数据错误时，立刻 `HATA_AUTOPLAY FAIL` 收场，不要占着位子等到时限。`-HataAutoplay=ending`：从严景倒下演到标题，再回渡口；种子是双数时嘉平、与市和孩子的名字都有，单数时都没有。`-HataAutoplay=game`：一份新存档，五章带结局一口气走完，路上故意死一回，末了查记录合没合上、各章的时间加起来对不对。流程检查的第五部分在 `HataFlowCheckFifth.cpp`：`-HataFlowCheck -HataFlowCheckFifth`，只看一段加 `-HataFlowCheckOnly=orders|monk|genkei|ending|skipped`。地图还没有的房间想先借别间的来看：`-HataMapInstead=room_ch5_shut_town:room_ch3_night_market,…`，打包的游戏里没有这个参数 |
| `SmokeChecks.cpp`、`HataFxTour.cpp`、`HataUiTourStage.cpp`、`HataAnimReview.cpp` | 都自己读 `enemies`，只读 `"enemies"` 那一项：多出来的 `"later"` 不碍事，要看点卯再读它 |

### 14.5 占位数据

`Tests/Data/chapter5/` 的排法和 `Content/Data` 一样，三个文件：`bosses/chapter5.json`、`run/chapter5.json`、`narrative/chapter5.json`（每个场景一句顶着，写字的两处也没有 `write_`，由 W14 换掉）。`enemies/chapter5.json`、`enemies/allies.json`、`combat/player_moves.json`、`bodies/chapter5.json` 已经是真的，在 `Content/Data` 里：没有第五章的 `run` 时谁也用不到。同名的真文件放进 `Content/Data`，占位的那一份就整个不算了，所以第一次提交先照抄占位的，再改（11.2）。测试里用 `Tests/Core/Chapter5.h`：`Placeholder5("run/chapter5.json")`、`Five()`、`Taisho()`。`python3 Tools/QA/validate_data.py --extra Tests/Data/chapter5` 连占位的一起查。

**并入的次序**：`bosses/chapter5.json` 先，`run/chapter5.json` 在后，`run/boons_taisho.json` 再后（同 12.5、13.5，次序反了编辑器里的游戏连第一章也开不了）。

### 14.6 文件归属（第五章）

每个文件只有一个主人。别人的文件要改，写进报告。没有写的照 12.6、13.6。

| 包 | 独占 |
|---|---|
| W0 军令与接口 | `Orders.cpp`、`RunOrders.cpp`、`Muster.cpp`、`Answers.cpp`、`GenkeiGround.*`、`Ending.cpp`、`EnemyCh5.cpp`、`EnemyAllies.cpp`、`Banner.cpp`、`Encounter.*`、`Content/Data/enemies/allies.json`、`Content/Data/enemies/chapter5.json`、`Content/Data/combat/`、`Tests/Data/chapter5/`、`Tests/Data/record/`、`read_record.py`、`test_orders*.cpp`、`test_run_orders.cpp`、`test_muster.cpp`、`test_ending.cpp`、`test_ch5_*.cpp`、`Chapter5.h`、`Career5.h`、`BotsOrders.h`、`replay_hashes_ch4.cpp`；做完以后归集成者 |
| W4d 严景 | `BossGenkei.cpp`、`Content/Data/bosses/chapter5.json`、`test_boss_genkei.cpp`、`BotsGenkei.h` |
| W5 恩赐 | `CombatBoons*.cpp`、`Boons.h`、`run/boons_taisho.json` 与它们的测试 |
| W2 跑局 | `Content/Data/run/chapter5.json`、`doors.json`、`test_run_chapter5.cpp` |
| W14 剧情 | `Content/Data/narrative/chapter5.json`、`Content/Data/story/`、`Docs/STORY.md`、`test_narrative_chapter5.cpp` |
| W8d 天守 | `room_kit_keep.py`、`kits/keep.json`、`kits/keep.materials.json` 与自己的 `fbx`、贴图；`things.json` 里 `pillar` 一行 |
| W6、W7、W9、W10、W11、W12、W13、W15 | 同 12.6，文件名里的 `ch3` 换成 `ch5` |
| 集成者 | 其余，同 12.6 |

- **可以加自己那一行的共用文件**：`bodies/chapter5.json`（自己的人）、`audio_events.json`（自己的 `mechanicState`、`bodyMaterial`）、`combat/things.json`（自己的 `tag`）、`AiShared.h`（自己的声明）、`Ai.cpp` 和 `Boss.cpp` 里登记脑和机制的那一行。
- 改了 `HataCore` 或它的数据，四遍都必须 PASS（第四章那一遍另外逐个比 `bosses`、`combat`、`enemies` 里的数：回放里有十几个数怎么改都看不出来，比如绯垣歇的刻数、鼓手的棍子、三郎太整个人、两处顿帧。多出来的只列出来，不算不同；有意改了第四章的数，就换新的参照提交）：`python3 Tools/QA/compare_replays.py e1e888a --seeds 200`，`… 203d1f9 --chapter 2 --seeds 200`，`… c53bec25 --chapter 3 --seeds 200`，`… 0e526c3a --chapter 4 --seeds 200`（第四章：整个闯关 `careers`、存档 `saves`、守旗 `hold`、争旗 `seize`、渡口 `ferry`、绯垣 `higaki` 和头一次见他 `first`）。第四章原来比的是 `8366b75c`，合完以后是 `aa97a883`；2026-12-25 有意改了第四章的数（绯垣 1550 血、两刀各 13、冲锋和肩撞把人推开，圈内收益 64 / 0.5 / 3，走空在首领面前不给加成，二选一的恩赐，商人来两次，几间房的编队和深度），从此比 `0e526c3a`。
