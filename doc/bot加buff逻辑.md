# Playerbots 机器人加 Buff 逻辑文档

## 一、总体架构

### 1.1 双引擎模型

每个 bot 运行两个独立的策略引擎：

| 引擎 | 代码入口 | 用途 |
|------|----------|------|
| **NonCombat Engine** | `AiFactory::AddDefaultNonCombatStrategies()` | 非战斗状态：buff、治疗、任务、移动等 |
| **Combat Engine** | `AiFactory::AddDefaultCombatStrategies()` | 战斗状态：循环技能、打断、减伤等 |

关键代码位置：
- 策略分配：[AiFactory.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Bot/Factory/AiFactory.cpp)
- 通用 buff 基础设施：[GenericBuffUtils.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/GenericBuffUtils.cpp)
- 通用 buff Action：[GenericSpellActions.h](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/GenericSpellActions.h)

### 1.2 Buff 相关基础设施

#### BUFF_TRIGGER / BuffTrigger
- **自 buff 触发**：`BuffTrigger("spell_name")` → 检测自身是否有某 buff，没有则触发。
- **队伍 buff 触发**：`BuffOnPartyTrigger("spell_name")` → 遍历队伍成员，找到缺少该 buff 的人作为目标。

#### BuffOnPartyAction
- 基类 `BuffOnPartyAction::Execute()` 自动调用 `UpgradeToGroupIfAppropriate()` 将单体 buff 升级为群体 buff（如有神器/足够的队伍人数）。

#### UpgradeToGroupIfAppropriate（通用 buff 升级逻辑）
定义在 [GenericBuffUtils.cpp:L87-L143](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/GenericBuffUtils.cpp#L87-L143)：

| 单体 buff | 群体升级版 | 条件 |
|-----------|-----------|------|
| `blessing of kings` | `greater blessing of kings` | 队内人数 ≥ `minBotsForGreaterBuff` 配置值 |
| `blessing of might` | `greater blessing of might` | 同上 |
| `blessing of wisdom` | `greater blessing of wisdom` | 同上 |
| `blessing of sanctuary` | `greater blessing of sanctuary` | 同上 |
| `mark of the wild` | `gift of the wild` | 同上 |
| `arcane intellect` | `arcane brilliance` | 同上 |
| `power word: fortitude` | `prayer of fortitude` | 同上 |

#### MakeAuraQualifierForBuff（光环检测合并）
定义在 [GenericBuffUtils.cpp:L26-L37](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/GenericBuffUtils.cpp#L26-L37)。确保检查单体和群体版本两者，避免重复 buff。

### 1.3 策略分配机制

在 `AddDefaultNonCombatStrategies()` 的末尾，**所有职业**都会添加一个通用策略集：

```cpp
nonCombatEngine->addStrategiesNoInit("nc", "food", "chat", "follow", "default", "quest", "loot",
                                    "gather", "duel", "pvp", "buff", "mount", "emote", nullptr);
```

其中 `"buff"` 策略需要各职业在 `AiObjectContext` 中注册才会生效。如果某职业没有注册 `"buff"`，这行代码**静默失败**，不会报错。

---

## 二、各职业 Buff 详细说明

### 2.1 战士（Warrior）

#### 相关文件
- NC 策略：[GenericWarriorNonCombatStrategy.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Warrior/Strategy/GenericWarriorNonCombatStrategy.cpp)
- AiObjectContext：[WarriorAiObjectContext.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Warrior/WarriorAiObjectContext.cpp)

#### Buff 相关策略

| 策略名 | 类名 | 来源 | 作用 |
|--------|------|------|------|
| *(无)* | - | - | 战士没有独立的 buff 策略工厂 |

#### NonCombat 策略分配（按天赋）

| 天赋 | 策略 | 说明 |
|------|------|------|
| 防护 | `tank assist` | 协助坦克，无 buff 策略 |
| 武器/狂暴 | `dps assist` | 协助 DPS，无 buff 策略 |
| **全部** | `"buff"` (全局) | **静默失败**，战士未注册 `"buff"` 策略 |

#### 战士实际拥有的 buff 能力

战士的所有 buff 技能（`battle shout`、`commanding shout`）在 Combat Engine 中使用：
- `battle shout` → 战斗中的 `BattleShoutTrigger` 触发
- `commanding shout` → 战斗中的 `CommandingShoutTrigger` 触发

这些是**自身 buff**，作用于战士自己，不会主动给队伍成员加。不过这些属于"光环效果"，团队成员在范围内自动受益。

#### 已知问题

- 战士没有注册 `"buff"` 策略，导致通用的 `"buff"` 静默失败。
- `battle shout` 只在战斗状态触发（Combat Engine），脱战后如果持续时间到了不会自动补。
- **暂无队伍 buff 缺失问题**（战士的 shout 是自身光环，不需要对每个队友单独施放）。

---

### 2.2 法师（Mage）

#### 相关文件
- NC 策略：[GenericMageNonCombatStrategy.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Mage/Strategy/GenericMageNonCombatStrategy.cpp)
- NC 策略头：[GenericMageNonCombatStrategy.h](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Mage/Strategy/GenericMageNonCombatStrategy.h)
- AiObjectContext：[MageAiObjectContext.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Mage/MageAiObjectContext.cpp)

#### Buff 相关策略

| 策略名 | 类名 | 功能 |
|--------|------|------|
| `buff` | `MageBuffStrategy` | 队伍智力 buff（`arcane intellect on party`）→ 自动升级为 `arcane brilliance` |
| `bmana` | `MageBuffManaStrategy` | 自身魔甲（`mage armor`） |
| `bdps` | `MageBuffDpsStrategy` | 自身熔岩甲（`molten armor`）→ 失败时 fallback 到魔甲 |

#### NonCombat 策略分配（按天赋）

| 天赋 | 额外策略 | Buff 效果 |
|------|----------|-----------|
| 奥术 | 全局 `"buff"` + `bdps` | ✅ 奥术智慧 + 熔岩甲 |
| 火焰 | 全局 `"buff"` + `bdps` | ✅ 奥术智慧 + 熔岩甲 |
| 冰霜 | 全局 `"buff"` + `bmana` | ✅ 奥术智慧 + 魔甲 |

#### NC 策略中的 buff 触发器

在 `GenericMageNonCombatStrategy::InitTriggers()` 中：
```
arcane intellect          → 单体智力（给自己）
no focus magic            → 给队友上专注魔法
apply oil                 → 给自己的武器上油
conjure mana gem          → 制造法力宝石
```

`MageBuffStrategy::InitTriggers()` 中：
```
arcane intellect on party → 给队友上智力（自动升级为 brilliant）
```

#### 分析结论

法师的 buff 逻辑**比较完整**：
- ✅ 全局 `"buff"` 策略已注册 → 队伍智力 buff 生效
- ✅ 单独的策略用于自身护甲选择（`bmana`/`bdps`）
- ✅ `arcane intellect` 在 NC 策略中负责给自己上
- ⚠️ 注意：`"buff"` 策略的 `arcane intellect on party` 只检查 `"party member without aura"`，如果队友已有任意智力 buff，不会再重复施放

---

### 2.3 牧师（Priest）

#### 相关文件
- NC 策略：[PriestNonCombatStrategy.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Priest/Strategy/PriestNonCombatStrategy.cpp)
- AiObjectContext：[PriestAiObjectContext.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Priest/PriestAiObjectContext.cpp)

#### Buff 相关策略

| 策略名 | 类名 | 功能 |
|--------|------|------|
| `buff` | `PriestBuffStrategy` | 队伍耐力 + 精神 buff |
| `rshadow` | `PriestShadowResistanceStrategy` | 暗影防护（自身+队伍） |

#### NonCombat 策略分配（按天赋）

| 天赋 | 额外策略 | Buff 效果 |
|------|----------|-----------|
| 戒律/神圣 | 全局 `"buff"` + `cure` | ✅ 耐力 + 精神 + 暗抗 |
| 暗影 | 全局 `"buff"` + `cure` | ✅ 耐力 + 精神 + 暗抗 |

#### NC 策略中的 buff 触发器

在 `PriestNonCombatStrategy::InitTriggers()` 中：
```
inner fire → 自身心灵之火
```

在 `PriestBuffStrategy::InitTriggers()` 中：
```
prayer of fortitude on party  → 团队耐力（优先施放）
prayer of spirit on party     → 团队精神
power word: fortitude on party → 单体耐力（fallback）
divine spirit on party         → 单体精神（fallback）
```

在 `PriestShadowResistanceStrategy::InitTriggers()` 中：
```
shadow protection           → 自身暗抗
shadow protection on party  → 队伍暗抗
```

#### 分析结论

牧师的 buff 逻辑**最完整**：
- ✅ 全局 `"buff"` 策略已注册
- ✅ 同时处理多个 buff（耐力、精神）
- ✅ 有群体版本的优先级处理
- ✅ 有单体版本的 fallback
- ✅ 暗抗作为独立策略，可通过 `nc +rshadow` 启用

---

### 2.4 术士（Warlock）

#### 相关文件
- NC 策略：[GenericWarlockNonCombatStrategy.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Warlock/Strategy/GenericWarlockNonCombatStrategy.cpp)
- AiObjectContext：[WarlockAiObjectContext.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Warlock/WarlockAiObjectContext.cpp)

#### Buff 相关策略

| 策略名 | 类名 | 功能 |
|--------|------|------|
| *(无 "buff")* | - | 术士没有注册 `"buff"` 策略 |
| *(无 bdps/bmana)* | - | 术士没有独立的 buff 策略 |

#### NonCombat 策略分配（按天赋）

| 天赋 | 策略 |
|------|------|
| 痛苦 | `felhunter` + `spellstone` + `dps assist` + `ss self` |
| 恶魔 | `felguard` + `spellstone` + `dps assist` + `ss self` |
| 毁灭 | `imp` + `firestone` + `dps assist` + `ss self` |

术士没有任何 `bdps`/`bmana`/`bhealth` 等 buff 策略。

#### NC 策略中的 buff 触发器

在 `GenericWarlockNonCombatStrategy::InitTriggers()` 中：
```
soul link        → 灵魂链接（恶魔天赋）
fel armor        → 邪甲术
no healthstone   → 制造治疗石
no soulstone     → 制造灵魂石
no pet           → 召唤宠物
```

#### 分析结论

- ⚠️ 术士没有 `"buff"` 策略 → 全局的 `"buff"` 对术士静默失败
- ⚠️ 术士的自我 buff 都在 NC 策略中，不依赖独立的 buff 策略
- ✅ 术士本质上没有队伍 buff 可以给其他玩家
- ✅ 自我 buff 逻辑完整（护甲、灵魂链接、治疗石/灵魂石）

---

### 2.5 圣骑士（Paladin）

#### 相关文件
- Buff 策略：[PaladinBuffStrategies.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Paladin/Strategy/PaladinBuffStrategies.cpp)
- NC 策略：[GenericPaladinNonCombatStrategy.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Paladin/Strategy/GenericPaladinNonCombatStrategy.cpp)
- Action：[PaladinActions.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Paladin/Action/PaladinActions.cpp)
- AiObjectContext：[PaladinAiObjectContext.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Paladin/PaladinAiObjectContext.cpp)

#### Buff 策略注册表

| 策略名 | 类名 | 用途 |
|--------|------|------|
| `bmana` | `PaladinBuffManaStrategy` | 智慧祝福 + 王者祝福 |
| `bhealth` | `PaladinBuffHealthStrategy` | 庇护祝福 |
| `bdps` | `PaladinBuffDpsStrategy` | 力量祝福（自动选力/智） |
| `bstats` | `PaladinBuffStatsStrategy` | 庇护祝福 + 王者祝福 |
| `barmor` | `PaladinBuffArmorStrategy` | 虔诚光环 |
| `baoe` | `PaladinBuffAoeStrategy` | 惩戒光环 |
| `bcast` | `PaladinBuffCastStrategy` | 专注光环 |
| `bspeed` | `PaladinBuffSpeedStrategy` | 十字军光环 |
| `bthreat` | `PaladinBuffThreatStrategy` | 正义之怒 |

⚠️ **圣骑士没有注册 `"buff"` 通用策略**，使用了独立的 `bmana`/`bdps`/`bhealth`/`bstats` 来替代。

#### NonCombat 策略分配（按天赋）

| 天赋 | 策略 | 会上的 buff |
|------|------|-----------|
| 神圣 | `bmana` + `bcast` | 智慧 + 王者 + 专注光环 |
| 防护 | `bthreat` + `barmor` + `bhealth` | 庇护 + 虔诚光环 |
| 惩戒 | `bdps` + `baoe` | 力量 + 惩戒光环 |

#### Combat 策略中的 buff/光环

| 天赋 | 策略 |
|------|------|
| 防护 | `tank` + `tank assist` + `bthreat` + `barmor` + `cure` |
| 神圣 | `heal` + `dps assist` + `cure` + `bcast` |
| 惩戒 | `dps` + `dps assist` + `cure` + `baoe` |

#### 各策略的触发器详情

**`PaladinBuffManaStrategy`（bmana — 神圣天赋使用）：**
```cpp
// PaladinBuffStrategies.cpp
blessing of wisdom on party → 智慧祝福（优先级 11.0）
blessing of kings on party  → 王者祝福（优先级 10.5）
```

**`PaladinBuffHealthStrategy`（bhealth — 防护天赋使用）：**
```cpp
// PaladinBuffStrategies.cpp（原始代码）
blessing of sanctuary on party → 庇护祝福（优先级 11.0）
// ⚠️ 没有力量祝福触发器
// ⚠️ 没有王者祝福触发器
```

**`PaladinBuffDpsStrategy`（bdps — 惩戒天赋使用）：**
```cpp
// PaladinBuffStrategies.cpp（原始代码）
blessing of might on party → 力量/智慧祝福（优先级 11.0）
// ⚠️ 没有王者祝福触发器
```

**`PaladinBuffStatsStrategy`（bstats — 未被使用）：**
```cpp
// PaladinBuffStrategies.cpp
blessing of sanctuary on party → 庇护祝福（优先级 12.0）
blessing of kings on party     → 王者祝福（优先级 11.0）
// ⚠️ 此策略从未被任何天赋分配
```

#### Action 层特殊逻辑（关键）

**祝福智能分配**（在 [PaladinActions.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Paladin/Action/PaladinActions.cpp) 中实现）：

- `GetActualBlessingOfMight(target)`：根据目标职业/天赋，决定给力量还是智慧祝福
  - 法师/牧师/术士 → 给智慧
  - 元素萨/恢复萨 → 给智慧
  - 平衡德/恢复德 → 给智慧
  - 神圣骑 → 给智慧
  - 其他 → 给力量

- `GetActualBlessingOfWisdom(target)`：根据目标职业/天赋，决定给智慧还是力量祝福
  - 战士/盗贼/DK/猎人 → 给力量
  - 增强萨 → 给力量
  - 野德 → 给力量
  - 防骑/惩戒骑 → 给力量
  - 其他 → 给智慧

- `GetActualBlessingOfSanctuary(target)`：只给坦克角色（有坦克天赋或策略的玩家）

- `CastBlessingOfKingsOnPartyAction::Execute()`：
  - 在 `bmana` 策略下：只给坦克上王者
  - 在 `bstats` 策略下：已有庇护的坦克不上王者（避免覆盖）
  - 单体模式下防骑如果自己是唯一骑士，不会给自己上王者（保护庇护）

- `CastBlessingOfSanctuaryOnPartyAction::Execute()`：
  - **只给坦克角色上庇护**（通过 `IsTankRole()` 判断）
  - 非坦克直接 `return false`

#### 已知问题

1. `"buff"` 通用策略**未注册**，全局 `addStrategy("buff")` 静默失败
2. `bhealth`（防骑策略）只有庇护祝福，**不含力量祝福和王者祝福**，导致防骑不会给队友上力量/王者
3. `bdps`（惩戒策略）只有力量祝福，**不含王者祝福**，导致惩戒骑不会给队友上王者
4. `bstats` 策略（庇护+王者）**从未被任何天赋使用**，是死代码
5. 庇护祝福的 Action 层只给坦克角色施放（`IsTankRole()` 过滤），5人队中如果只有防骑自己是坦克，只会给自己上庇护

---

### 2.6 德鲁伊（Druid）

#### 相关文件
- NC 策略：[GenericDruidNonCombatStrategy.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Druid/Strategy/GenericDruidNonCombatStrategy.cpp)
- AiObjectContext：[DruidAiObjectContext.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Druid/DruidAiObjectContext.cpp)

#### Buff 相关策略

| 策略名 | 类名 | 功能 |
|--------|------|------|
| `buff` | `GenericDruidBuffStrategy` | 队伍爪子 + 荆棘术 |

#### NonCombat 策略分配（按天赋）

| 天赋 | 额外策略 | Buff 效果 |
|------|----------|-----------|
| 平衡 | 全局 `"buff"` + `cure` | ✅ 爪子 + 荆棘（所有队友） |
| 恢复 | 全局 `"buff"` + `cure` | ✅ 爪子 + 荆棘 |
| 野性 | 全局 `"buff"` | ✅ 爪子 + 荆棘 |

#### NC 策略中的 buff 触发器

在 `GenericDruidNonCombatStrategy::InitTriggers()` 中：
```
mark of the wild → 自身爪子（优先级 14.0）
```

在 `GenericDruidBuffStrategy::InitTriggers()` 中：
```
mark of the wild on party → 队伍爪子（升级为 gift of the wild）
thorns on main tank       → 荆棘术给主坦克
thorns                    → 自身荆棘术
```

#### ActionNode 中的前置条件

德鲁伊的 NC 策略中，所有 buff/治疗 Action 都要求先变回人形态：
```cpp
thorns → 前置: caster form
mark of the wild → 前置: caster form
mark of the wild on party → 前置: caster form
```

#### 分析结论

- ✅ 全局 `"buff"` 策略已注册
- ✅ 爪子有自我 buff 和队伍 buff 双重触发器
- ✅ 荆棘术有针对坦克的专门策略（`thorns on main tank`）
- ✅ 变身形态的前置条件处理完整

---

### 2.7 死亡骑士（Death Knight）

#### 相关文件
- NC 策略：[GenericDKNonCombatStrategy.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Dk/Strategy/GenericDKNonCombatStrategy.cpp)
- AiObjectContext：[DKAiObjectContext.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Dk/DKAiObjectContext.cpp)

#### Buff 相关策略

| 策略名 | 类名 | 功能 |
|--------|------|------|
| `bdps` | `DKBuffDpsStrategy` | **空实现**，没有注册任何触发器 |

#### NonCombat 策略分配（按天赋）

| 天赋 | 策略 |
|------|------|
| 鲜血 | `tank assist` |
| 冰霜 | `frost aoe` + `dps assist` |
| 邪恶 | `unholy aoe` + `dps assist` |

⚠️ **DK 在 AiFactory::AddDefaultNonCombatStrategies 中没有任何 buff 策略分配**。

#### NC 策略中的 buff 触发器

在 `GenericDKNonCombatStrategy::InitTriggers()` 中：
```
horn of winter → 自身寒冬号角（优先级 21.0）
bone shield    → 自身白骨之盾（优先级 21.0）
no pet         → 召唤亡灵
```

#### `DKBuffDpsStrategy` 分析

```cpp
void DKBuffDpsStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // 完全空的！
}
```

这个策略被注册了但从未在任何天赋中启用，且即使启用也不做任何事。

#### 分析结论

- ⚠️ 没有 `"buff"` 通用策略 → 全局 `"buff"` 静默失败
- ⚠️ `bdps` 策略是空实现
- ✅ DK 的自我 buff（号角、骨盾）在 NC 策略中完整处理
- ✅ DK 本质上没有需要给队友施放的 buff（号角是自身光环效果）

---

### 2.8 潜行者（Rogue）

#### 相关文件
- NC 策略：[GenericRogueNonCombatStrategy.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Rogue/Strategy/GenericRogueNonCombatStrategy.cpp)
- AiObjectContext：[RogueAiObjectContext.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Rogue/RogueAiObjectContext.cpp)

#### Buff 相关策略

盗贼**没有任何 buff 相关策略**，也没有注册 `"buff"`。

#### NonCombat 策略分配

所有天赋统一：`melee`/`dps` + `dps assist` + `aoe`

#### NC 策略中的"类 buff"触发器

在 `GenericRogueNonCombatStrategy::InitTriggers()` 中：
```
main hand weapon no enchant → 主手上速效毒药
off hand weapon no enchant  → 副手上致命毒药
```

毒药相当于盗贼的自我 buff，由 `UseInstantPoisonAction` / `UseDeadlyPoisonAction` 处理。

#### 分析结论

- ⚠️ 没有 `"buff"` 策略 → 全局静默失败（但盗贼本身也没有队伍 buff 可给）
- ✅ 毒药自动涂抹逻辑完整
- ✅ 战斗中有 `slice and dice`、`hunger for blood` 等自我 buff

---

### 2.9 猎人（Hunter）

#### 相关文件
- NC 策略：[GenericHunterNonCombatStrategy.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Hunter/Strategy/GenericHunterNonCombatStrategy.cpp)
- Buff 策略：[HunterBuffStrategies.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Hunter/Strategy/HunterBuffStrategies.cpp)
- AiObjectContext：[HunterAiObjectContext.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Hunter/HunterAiObjectContext.cpp)

#### Buff 相关策略

| 策略名 | 类名 | 功能 |
|--------|------|------|
| `bdps` | `HunterBuffDpsStrategy` | 雄鹰守护（或龙鹰守护） |
| `bmana` | `HunterBuffManaStrategy` | 蝰蛇守护 |
| `bspeed` | `HunterBuffSpeedStrategy` | 豹群守护 |
| `rnature` | `HunterNatureResistanceStrategy` | 野性守护 |

⚠️ **猎人没有注册 `"buff"` 通用策略**。

#### NonCombat 策略分配（按天赋）

| 天赋 | 策略 |
|------|------|
| 兽王 | `bdps` + `dps assist` + `pet` |
| 射击 | `bdps` + `dps assist` + `pet` |
| 生存 | `bdps` + `dps assist` + `pet` |

#### NC 策略中的 buff 触发器

在 `GenericHunterNonCombatStrategy::InitTriggers()` 中：
```
trueshot aura → 强击光环（队伍受益的自身光环）
apply stone   → 磨刀石
apply oil     → 上油
```

在 `HunterBuffDpsStrategy::InitTriggers()` 中：
```
aspect of the hawk → 雄鹰守护（优先尝试龙鹰守护）
```

#### 分析结论

- ⚠️ 没有 `"buff"` 通用策略
- ⚠️ 所有 Aspect 策略都是**自身 buff**（守护），不影响队友
- ✅ `trueshot aura` 在 NC 策略中作为自身光环处理
- ✅ 猎人的 Aspects 本质上是自身 buff，不涉及队伍成员

---

### 2.10 萨满（Shaman）

#### 相关文件
- NC 策略：[ShamanNonCombatStrategy.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Shaman/Strategy/ShamanNonCombatStrategy.cpp)
- 图腾策略：[TotemsShamanStrategy.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Shaman/Strategy/TotemsShamanStrategy.cpp)
- AiObjectContext：[ShamanAiObjectContext.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Class/Shaman/ShamanAiObjectContext.cpp)

#### Buff 相关策略

萨满**没有独立的 buff 策略**（没有 `"buff"`、`bdps`、`bmana` 等注册），所有团队增益通过**图腾策略**实现。

图腾策略按四大元素分类注册：

**大地图腾**：
| 策略名 | 类名 | 功能 |
|--------|------|------|
| `strength of earth` | `StrengthOfEarthTotemStrategy` | 力量图腾 |
| `stoneskin` | `StoneclawTotemStrategy` | 石肤图腾 |
| `tremor` | `EarthTotemStrategy` | 战栗图腾 |
| `earthbind` | `EarthbindTotemStrategy` | 地缚图腾 |

**火焰图腾**：
| 策略名 | 类名 | 功能 |
|--------|------|------|
| `searing` | `SearingTotemStrategy` | 灼热图腾 |
| `magma` | `MagmaTotemStrategy` | 熔岩图腾 |
| `flametongue` | `FlametongueTotemStrategy` | 火舌图腾 |
| `wrath` | `TotemOfWrathStrategy` | 愤怒图腾（未学则 fallback 火舌） |
| `frost resistance` | `FrostResistanceTotemStrategy` | 冰抗图腾 |

**水源图腾**：
| 策略名 | 类名 | 功能 |
|--------|------|------|
| `healing stream` | `HealingStreamTotemStrategy` | 治疗之泉图腾 |
| `mana spring` | `ManaSpringTotemStrategy` | 法力之泉图腾 |
| `cleansing` | `CleansingTotemStrategy` | 净化图腾（未学则 fallback 法力之泉） |
| `fire resistance` | `FireResistanceTotemStrategy` | 火抗图腾 |

**空气图腾**：
| 策略名 | 类名 | 功能 |
|--------|------|------|
| `wrath of air` | `WrathOfAirTotemStrategy` | 空气之怒图腾（未学则 fallback 根基） |
| `windfury` | `WindfuryTotemStrategy` | 风怒图腾（未学则 fallback 根基） |
| `nature resistance` | `NatureResistanceTotemStrategy` | 自然抗图腾 |
| `grounding` | `GroundingTotemStrategy` | 根基图腾 |

#### NonCombat 策略分配

萨满在 `AiFactory::AddDefaultNonCombatStrategies()` 中没有获得独立的 buff 策略。图腾策略在 **Combat Engine** 中分配：

| 天赋 | 图腾组合 |
|------|----------|
| 元素 | 大地：`stoneskin` / 火焰：`wrath` / 水：`mana spring` / 空气：`wrath of air` |
| 增强 | 大地：`strength of earth` / 火焰：`magma` / 水：`healing stream` / 空气：`windfury` |
| 恢复 | 大地：`stoneskin` / 火焰：`flametongue` / 水：`mana spring` / 空气：`wrath of air` |

#### NC 策略中的自我 buff 触发器

在 `ShamanNonCombatStrategy::InitTriggers()` 中：
```
元素：main hand weapon no imbue → 火舌武器 / water shield → 水盾
增强：main hand weapon no imbue → 风怒武器 / off hand → 火舌 / lightning shield → 闪电盾
恢复：main hand weapon no imbue → 大地生命武器 / water shield → 水盾
全部：water breathing / water walking（自身+队伍，游泳时）
```

#### 分析结论

- ⚠️ 没有 `"buff"` 通用策略
- ✅ 图腾系统设计完整，每种元素有独立策略可自由组合
- ✅ 图腾有 fallback 机制（未学高级图腾时自动降级）
- ✅ 图腾在 Combat Engine 中分配（战斗状态），NonCombat 中通过 `totemic recall` 管理
- ✅ 武器附魔根据不同天赋自动选择
- ✅ 水盾/闪电盾根据天赋自动选择

---

## 三、通用基础设施总结

### 3.1 策略注册对比表

| 职业 | `"buff"` 策略 | 独立 buff 策略 | 队伍 buff 效果 |
|------|:---:|------|------|
| 战士 | ❌ | 无 | 无（shout 是自身光环） |
| 法师 | ✅ | `bmana`/`bdps` | ✅ 奥术智慧 |
| 牧师 | ✅ | `rshadow` | ✅ 耐力/精神/暗抗 |
| 术士 | ❌ | 无 | 无 |
| 圣骑士 | ❌ | `bmana`/`bdps`/`bhealth`/`bstats`/`barmor`/`baoe`/`bcast`/`bspeed`/`bthreat` | ✅ 祝福体系 |
| 德鲁伊 | ✅ | 无 | ✅ 爪子/荆棘 |
| 死亡骑士 | ❌ | `bdps`(空) | 无（号角是自身光环） |
| 潜行者 | ❌ | 无 | 无 |
| 猎人 | ❌ | `bdps`/`bmana`/`bspeed`/`rnature` | ✅ 强击光环(自身) |
| 萨满 | ❌ | 图腾策略 | ✅ 图腾体系 |

### 3.2 策略添加流程图

```
AddDefaultNonCombatStrategies()
├── 职业 switch（根据天赋分配职业特定策略）
│   ├── Paladin: bthreat/barmor/bhealth/bdps/bmana/bcast/baoe
│   ├── Hunter:  bdps
│   ├── Shaman:  bmana/bdps
│   ├── Mage:    bmana/bdps
│   └── 其他:    无
│
├── 根据角色判断（healer → save mana, healer dps）
│
└── 全局: "nc", "food", "chat", "follow", "default", "quest", "loot",
           "gather", "duel", "pvp", "buff", "mount", "emote"
                    ↑
              只有注册了 "buff" 的职业才生效
              (Mage, Priest, Druid)
```

### 3.3 关键设计模式

1. **策略注册**：每个职业在自己的 `XxxAiObjectContext.cpp` 中注册 `creators["buff"]`
2. **触发器**：`BuffTrigger`（自身）/ `BuffOnPartyTrigger`（队伍）→ 检查缺 buff 的目标
3. **Action 执行**：`BuffOnPartyAction` → 找到目标 → 调用 `UpgradeToGroupIfAppropriate()` → 施放
4. **群体升级**：通过 `GenericBuffUtils` 自动从单体升到群体版本
5. **光环检测合并**：通过 `MakeAuraQualifierForBuff` 同时检查单体和群体版本

---

## 四、已知问题汇总

| 编号 | 职业 | 问题 | 严重程度 |
|------|------|------|----------|
| 1 | 圣骑士 | `bhealth`（防骑）策略只有庇护祝福，缺少力量和王者祝福 | 🔴 高 |
| 2 | 圣骑士 | `bdps`（惩戒）策略缺少王者祝福 | 🔴 高 |
| 3 | 圣骑士 | `bstats` 策略从未被任何天赋使用，是死代码 | 🟡 中 |
| 4 | 圣骑士 | 没有注册 `"buff"` 通用策略 | 🟡 中 |
| 5 | 圣骑士 | 庇护祝福 Action 层只给坦克施放，5人队中防骑只给自己上 | 🟡 中 |
| 6 | 战士 | 没有注册 `"buff"` 策略 | 🟢 低（无队伍buff可给） |
| 7 | 术士 | 没有注册 `"buff"` 策略 | 🟢 低（无队伍buff可给） |
| 8 | 死亡骑士 | 没有注册 `"buff"` 策略 | 🟢 低（无队伍buff可给） |
| 9 | 死亡骑士 | `DKBuffDpsStrategy` 是空实现 | 🟢 低 |
| 10 | 潜行者 | 没有注册 `"buff"` 策略 | 🟢 低（无队伍buff可给） |
| 11 | 猎人 | 没有注册 `"buff"` 策略 | 🟡 低（aspects是自身buff） |
| 12 | 萨满 | 没有注册 `"buff"` 策略 | 🟢 低（图腾在Combat Engine） |

---

## 五、各策略包含的 Buff / 光环效果一览

根据代码当前状态，各职业在 NonCombat 引擎中能提供的队伍 buff 效果：

| 职业 | 天赋 | 给队伍上的 buff |
|------|------|----------------|
| 战士 | 全部 | *(无 — shout 是战斗中的自身光环)* |
| 法师 | 全部 | 奥术智慧 |
| 牧师 | 全部 | 真言术：韧 + 神圣之灵 |
| 圣骑士 | 神圣 | 智慧祝福 + 王者祝福 |
| 圣骑士 | 防护 | 庇护祝福（仅坦克） |
| 圣骑士 | 惩戒 | 力量祝福 |
| 德鲁伊 | 全部 | 野性印记 + 荆棘术 |
| 死亡骑士 | 全部 | *(无 — 号角是自身光环)* |
| 潜行者 | 全部 | *(无)* |
| 猎人 | 全部 | *(无 — 守护/光环均为自身效果)* |
| 萨满 | 全部 | *(无 — 图腾在 Combat Engine 中)* |

> **注意**：圣骑士的 `bmana`/`bdps`/`bhealth` 三套策略各有缺失：
> - `bmana`（神圣）：缺少力量祝福
> - `bhealth`（防护）：缺少力量祝福和王者祝福
> - `bdps`（惩戒）：缺少王者祝福
> - `bstats` 策略（庇护+王者）存在但未被任何天赋分配
