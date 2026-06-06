# Playerbots 机器人装备比对与自动穿戴逻辑

## 一、总体架构

Bot 的装备比对和自动穿戴系统由以下三个核心组件协作完成：

| 组件 | 代码文件 | 用途 |
|------|----------|------|
| **StatsWeightCalculator** | [StatsWeightCalculator.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Mgr/Item/StatsWeightCalculator.cpp) | 根据职业天赋计算装备的"权重分数" |
| **ItemUsageValue** | [ItemUsageValue.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Value/ItemUsageValue.cpp) | 判断一件物品的使用方式（装备/替换/分解/出售等） |
| **EquipAction** | [EquipAction.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/EquipAction.cpp) | 实际执行装备穿戴操作 |

工作流程：
```
物品进入背包（拾取/交易/购买）
    └─ EquipUpgradesAction::Execute()                 ← 触发条件：自动装备开关开启 或 是随机Bot
           └─ 遍历背包中所有物品
                  └─ ItemUsageValue::Calculate()       ← 判断物品用途
                         └─ QueryItemUsageForEquip()   ← 核心：用分数比对
                                ├─ 注意：比对时 SetItemSetBonus(false)、SetOverflowPenalty(false)
                                ├─ 即临时禁用套装奖励和溢出惩罚，仅比较基础属性
                                └─ StatsWeightCalculator::CalculateItem()  ← 计算新/旧物品分数
                                     └─ 比较：newScore > oldScore * threshold
                                          ├─ 空槽位 → ITEM_USAGE_EQUIP
                                          ├─ 更好   → ITEM_USAGE_REPLACE
                                          └─ 不好   → ITEM_USAGE_NONE
```

## 二、核心判断引擎：StatsWeightCalculator

**代码位置**：[StatsWeightCalculator.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Mgr/Item/StatsWeightCalculator.cpp)

### 2.1 角色类型判定

在构造函数中，根据 bot 的职业和天赋自动判定角色类型：

```cpp
if (IsHeal(player))       → CollectorType::SPELL_HEAL   // 治疗
else if (IsCaster(player)) → CollectorType::SPELL_DMG    // 法系DPS
else if (IsTank(player))   → CollectorType::MELEE_TANK   // 坦克
else if (IsMelee(player))  → CollectorType::MELEE_DMG    // 近战DPS
else                       → CollectorType::RANGED        // 远程物理
```

### 2.2 分数计算公式

每件装备的最终分数按以下步骤计算：

#### 第1步：收集装备属性

通过 `StatsCollector` 收集装备上的所有统计属性（含随机附魔），共涵盖 26 种属性类型（枚举定义于 [StatsCollector.h](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Mgr/Item/StatsCollector.h)）：

| 类别 | 属性 |
|------|------|
| 基础属性 | 敏捷(Agility)、力量(Strength)、智力(Intellect)、精神(Spirit)、耐力(Stamina) |
| 物理DPS | 命中(Hit)、暴击(Crit)、急速(Haste)、攻击强度(AP)、破甲(Armor Pen.)、精准(Expertise)、近战武器DPS、远程武器DPS |
| 坦克 | 护甲(Armor)、防御(Defense)、躲闪(Dodge)、招架(Parry)、格挡值(Block Value)、格挡等级(Block Rating)、韧性(Resilience) |
| 法系 | 法术强度(Spell Power)、法术穿透(Spell Penetration) |
| 治疗 | 治疗强度(Heal Power)、法力回复(Mana Regen.)、生命回复(Health Regen.) |
| 通用 | 奖励属性(Bonus，未识别属性统一归入) |

#### 第2步：属性溢出惩罚（Overflow Penalty）

如果 bot 的某项属性已超过硬上限，装备上的该属性将不再计入分数。阈值定义于 [StatsWeightCalculator.h](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Mgr/Item/StatsWeightCalculator.h)：

| 属性 | 硬上限 | 说明 |
|------|--------|------|
| 法术命中 | 14% | 对83级首领满命中 |
| 近战命中 | 8% | 对83级首领满命中 |
| 远程命中 | 8% | 对83级首领满命中 |
| 精准 | 26 | 消除首领躲闪 + 招架 |
| 防御技能 | 140 | 防御等级溢出值 |
| 破甲 | 100% | 护甲穿透溢出值 |

**特殊命中判定**：邪DK、增强萨、潜行者使用的是法术命中上限（因为其部分技能为法术判定）。

#### 第3步：属性权重计算

**基础权重**（所有角色通用）：

```
耐力(Stamina)    +0.1
护甲(Armor)      +0.001
奖励(Bonus)       +1.0
近战武器DPS      +0.01
远程武器DPS      +0.01
```

**不同职业天赋的专有权重**（以下为关键示例，完整列表见 [StatsWeightCalculator.cpp 第 189-360 行](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Mgr/Item/StatsWeightCalculator.cpp#L189-L360)）：

| 职业/天赋 | 核心属性权重 |
|-----------|------------|
| **狂暴战** | 力量 2.6、敏捷 1.8、AP 1.0、命中 2.3、暴击 2.2、破甲 2.1、精准 2.5、急速 1.8、近战DPS 7.0 |
| **武器战** | 力量 2.3、敏捷 1.6、AP 1.0、命中 2.0、暴击 1.9、破甲 1.7、精准 1.4、急速 0.8、近战DPS 7.0 |
| **防战/防骑** | 耐力 3.5、敏捷 2.0、力量 1.0、护甲 0.15、防御 2.5、招架 2.0、躲闪 2.0、命中 2.0、精准 3.0、格挡等级 1.0、格挡值 0.5、AP 0.2、近战DPS 2.0 |
| **血DK** | 耐力 3.5、敏捷 2.0、力量 1.0、防御 3.5、招架 2.0、躲闪 2.0、命中 2.0、精准 3.5、AP 0.2、近战DPS 2.0 |
| **惩戒骑** | 力量 2.5、敏捷 1.6、AP 1.0、智力 0.1、法强 0.3、破甲 1.5、命中 1.9、暴击 1.7、精准 2.0、急速 1.6、近战DPS 9.0 |
| **冰DK** | 力量 2.8、敏捷 1.7、AP 1.0、破甲 2.7、命中 2.3、暴击 2.2、精准 2.5、急速 2.1、近战DPS 7.0 |
| **邪DK** | 力量 2.5、敏捷 0.9、AP 1.0、破甲 1.3、命中 2.2、暴击 1.7、精准 1.5、急速 1.8、近战DPS 5.0 |
| **战斗贼** | 敏捷 1.9、力量 1.1、AP 1.0、破甲 1.8、命中 2.1、暴击 1.4、精准 2.0、急速 1.7、近战DPS 7.0 |
| **猫德** | 敏捷 2.2、力量 2.4、AP 1.0、破甲 2.3、命中 1.9、暴击 1.5、精准 2.1、急速 2.1、近战DPS 15.0 |
| **熊德(坦克)** | 耐力 4.0、力量 2.4、敏捷 2.2、AP 1.0、精准 3.7、命中 3.0、暴击 1.3、急速 2.3、防御 0.3、躲闪 0.7、护甲 0.15、近战DPS 3.0 |
| **增强萨** | 敏捷 1.4、力量 1.1、智力 0.3、AP 1.0、法强 0.95、破甲 0.9、命中 2.1、暴击 1.5、精准 2.0、急速 1.8、近战DPS 8.5 |
| **生存/兽王猎** | 敏捷 2.5、AP 1.0、破甲 1.5、命中 1.7、暴击 1.4、急速 1.6、远程DPS 7.5 |
| **射击猎** | 敏捷 2.3、AP 1.0、破甲 2.25、命中 2.1、暴击 2.0、急速 1.8、远程DPS 10.0 |
| **火法** | 智力 0.3、法强 1.0、命中 1.2、暴击 1.1、急速 0.8、精神 0.7、远程DPS 1.0 |
| **痛苦术/暗牧/鸟德** | 智力 0.3、法强 1.0、命中 1.1、急速 1.0、暴击 0.8、精神 0.6、远程DPS 1.0 |
| **奶骑/奶萨** | 智力 0.9、精神 0.15、治疗强度 1.0、法力回复 0.9、急速 0.8、暴击 0.6 |
| **奶牧/奶德** | 智力 0.8、精神 0.6、治疗强度 1.0、法力回复 0.9、急速 0.8、暴击 0.6、远程DPS 1.0 |

**附加权重**（天赋/技能加成调整）：

- 猎人（有"死亡标记"/34484）：智力 +1.1
- 猎人（有"巨兽之王"套装/56341）：耐力 +0.3
- 战士（有"泰坦之握"叠加/61222）：护甲 +0.03
- 萨满（有"精神敏锐"/51885）：智力 +1.1

**属性权重微调**：当破甲值超过 50 时，破甲权重额外乘以 1.2。

#### 第4步：物品类型惩罚

对武器类型进行惩罚调整：

- **双手武器** (`INVTYPE_2HWEAPON`)：分数 × 0.5
- **不适合双手的天赋使用双手武器**（能双持的增强萨、潜行者、冰DK、能双持但无泰坦之握的狂暴战、防战、防骑）：在上述基础上再 × 0.1
- **适合双手的天赋使用单手武器**（不双持的猎人/狂暴战、武器战、猫德、惩戒骑、血DK、不双持的增强萨）：× 0.1
- **施法职业主手武器**（法师、牧师、术士、德鲁伊、不双持的萨满）：× 0.65
- **泰坦之握狂暴战使用单手武器/非泰坦双手武器**（单手武器、长柄、法杖）：× 0.1。注：长柄/法杖先受双手武器 ×0.5 再 ×0.1，总 ×0.05
- **猎人投掷武器**：× 0.1
- **刺杀/敏锐贼匕首专精**（10级以上）：× 1.5
- **潜行者剑/斧专精**（有"剑刃乱舞"/13964）：× 1.1
- **战士长柄/双手斧专精**（有"武器专精"/12785）：× 1.1
- **DK单手武器专精**（有"冰霜领域"/50138）：× 1.3
- **增强萨慢速武器**（攻速 > 2.5秒）：× 1.1

#### 第5步：套装奖励

```cpp
如果物品属于某套装(ItemSet)：
    计算当前已装备的该套装数量 N
    如果 N < 最大套装件数：分数 × (1 + 0.1 * N)   // 每件已装备增加10%
    如果 N == 最大件数：   分数 × 1.0               // 已激活全部效果
如果该物品是该套装第一件： 分数 × 1.05             // 首件额外5%奖励
```

#### 第6步：插槽奖励

```
分数 × (1 + 插槽数量 × 0.03)  // 每个插槽增加3%的价值
```

#### 第7步：品质/等级混合（Quality Blend）

将品质和物品等级转化为最终倍率：

```cpp
最终分数 = 原始分数 × CalcMixedGearScore(物品等级, 品质)
```

其中 `CalcMixedGearScore` 将物品等级和品质综合计算为一个倍率值，传家宝物品使用玩家等级按史诗品质计算。

---

## 三、装备比对与判定逻辑

**代码位置**：[ItemUsageValue.cpp 第 283-437 行](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Value/ItemUsageValue.cpp#L283-L437)

### 3.1 前置检查

在进入分数比对之前，需要满足以下条件：

1. **Bot 可以使用该物品**（职业、等级等要求满足）
2. **物品可装备**（`InventoryType != INVTYPE_NON_EQUIP`）
3. **唯一装备检查**：唯一装备（`ITEM_FLAG_UNIQUE_EQUIPPABLE`）如果已穿戴则不再考虑
4. **弹药检查**：箭袋只有猎人才需要
5. **容器检查**：背包只替换比当前最小的背包更大的
6. **武器/护甲精通检查**：通过 `sRandomItemMgr.CanEquipWeapon()` 和 `CanEquipArmor()` 验证

### 3.2 分数比对核心逻辑（重要差异）

**注意**：在 `QueryItemUsageForEquip` 中进行分数比对时，StatsWeightCalculator 的以下两个功能会被**临时禁用**：

```cpp
calculator.SetItemSetBonus(false);    // 不计算套装奖励
calculator.SetOverflowPenalty(false); // 不计算溢出惩罚
```

这意味着装备比对仅基于**基础属性权重 + 物品类型惩罚 + 插槽奖励 + 品质/等级混合**，不包含套装效果和命中/精准等溢出调整。这避免了因已装备多件套装而对单件新装备产生误判。

```cpp
float newScore  = calculator.CalculateItem(新物品ID, 随机附魔ID);
float oldScore  = calculator.CalculateItem(旧物品ID, 随机附魔ID);

if (newScore > oldScore * sPlayerbotAIConfig.equipUpgradeThreshold)
    应该装备;
```

### 3.3 升级阈值（Upgrade Threshold）

**配置项**：`AiPlayerbot.EquipUpgradeThreshold`，**默认值 1.1**

这意味着只有当新物品的评分**高于旧物品评分 10%以上**时，bot 才会替换装备。这个设计是为了：

- 避免因为微小差距而频繁换装
- 减少对附魔/宝石已被应用到旧装备的浪费
- 在实际比对中，`ITEM_USAGE_REPLACE` 状态的判定也需要通过此阈值

### 3.4 不同场景的判定结果

| 场景 | 返回值 | 说明 |
|------|--------|------|
| 该槽位为空 | `ITEM_USAGE_EQUIP` | 直接装备 |
| 新装备分数 > 旧装备 × 阈值 | `ITEM_USAGE_REPLACE` | 替换更好 |
| 旧装备更好但新装备也可装备 | `ITEM_USAGE_BAD_EQUIP` | 不替换但可留着 |
| 旧装备损坏新装备完好 | `ITEM_USAGE_EQUIP` → `ITEM_USAGE_BROKEN_EQUIP` | 紧急替换 |
| 唯一装备已穿戴 | `ITEM_USAGE_NONE` | 不处理 |

对于**双槽位装备（戒指、饰品）**以及**可双持武器**，系统会分别检查两个槽位，选择最优替换方案：
- 戒指/饰品：两边都满时，替换两者中分数较低的（仅当新物品分数高于该槽）
- 双手武器（双持/泰坦之握）：优先对比主手，再对比副手

### 3.5 胸甲类型优先判定

对于护甲类装备，只有当新物品的护甲子类型（布/皮/锁/板）**不低于**旧物品时，才允许替换：

```cpp
if (oldItemProto->SubClass <= newItemProto->SubClass)  // 板甲 > 锁甲 > 皮甲 > 布甲
    允许替换;
```

这确保了 bot 不会把板甲换成布甲。

---

## 四、武器双持与泰坦之握特殊处理

武器有**两层**处理逻辑：

**第一层：判定层**（[ItemUsageValue.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Value/ItemUsageValue.cpp) 的 `QueryItemUsageForEquip`）
- 判断物品用途（EQUIP/REPLACE/BAD_EQUIP），使用 equipUpgradeThreshold 阈值
- 对双手武器做双槽位检查（主手+副手）

**第二层：执行层**（[EquipAction.cpp 第 112-233 行](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/EquipAction.cpp#L112-L233) 的 `EquipItem`）
- 独立重新计算武器分数（不使用 upgradeThreshold，直接用 `>` 比较）
- 决定具体装备到主手还是副手：

```
1. 计算新武器、主手、副手的分数（使用 StatsWeightCalculator，同样禁用 ItemSetBonus/OverflowPenalty）
2. 确定新武器的可装备位置：
   - 单手（WEAPON/WEAPONMAINHAND） → 可主手
   - 单手（WEAPON/WEAPONOFFHAND） → 可副手
   - 双手 + 泰坦之握有效武器（斧/锤/剑） → 可主手、可副手
3. 优先级1：比主手好 → 装备到主手，如果旧主手能放副手且比当前副手好则自动挪过去
4. 优先级2：不如主手但比副手好 → 装备到副手
```

---

## 五、自动穿戴触发时机

Bot 会在以下时机自动检查背包中是否有更好的装备：

### 5.1 战利品拾取

[LootRollAction.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/LootRollAction.cpp) 中，Bot 对武器和护甲物品根据 `ItemUsage` 决定需求/贪婪/放弃：
- `ITEM_USAGE_EQUIP` / `ITEM_USAGE_REPLACE` / `ITEM_USAGE_BAD_EQUIP` → **需求（NEED）**
- 其他有用用途（`ITEM_USAGE_SKILL`/`USE`/`DISENCHANT`/`AH`/`VENDOR`） → **贪婪（GREED）**
- 无用（`ITEM_USAGE_NONE`） → **放弃（PASS）**

此外，受 `AiPlayerbot.LootRollLevel` 配置控制：
- 设为 `0`：一律放弃（PASS）
- 设为 `1`：需求降级为贪婪，贪婪降级为放弃（保守模式）
- 设为 `2`（默认）：按上述正常逻辑判定

护甲代币（`ITEM_CLASS_MISC` + `ITEM_SUBCLASS_JUNK` + `ITEM_QUALITY_EPIC`）会通过 `CanBotUseToken` 单独判定是否可需求。

### 5.2 战利品拾取后自动装备

[EquipUpgradesAction](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/EquipAction.cpp#L323-L372) 在物品拾取完成后自动触发，遍历背包中所有物品，找出所有 `ITEM_USAGE_EQUIP` / `ITEM_USAGE_REPLACE` / `ITEM_USAGE_BAD_EQUIP` 的物品并执行装备。

### 5.3 交易接受后自动装备

当交易状态变为 `TRADE_STATUS_TRADE_ACCEPT` 时同样会触发 `EquipUpgradesAction`。

### 5.4 初始化装备选择

[PlayerbotFactory::InitEquipment](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Bot/Factory/PlayerbotFactory.cpp#L1707-L1906) 在 Bot 首次创建或刷新时，使用 `StatsWeightCalculator` 从候选装备池中为每个槽位选择分数最高的装备。增量更新时（非持久化模式，即 `equipmentPersistence=false` 或等级低于持久化门槛），使用 1.2 倍阈值（`bestScoreForSlot < 1.2 * oldScore` 时不会替换）。注意：当 `equipmentPersistence=true` 且等级达标时，`InitEquipment` 会被完全跳过以保留现有装备。

### 5.5 控制开关

**配置项**：`AiPlayerbot.AutoEquipUpgradeLoot`，默认值 `true`

- 设为 `false` 会禁用**非随机Bot**的自动装备升级功能
- 随机 Bot（`IsRandomBot`）始终会启用自动装备升级

---

## 六、相关配置项汇总

| 配置项 | 默认值 | 说明 |
|--------|--------|------|
| `AiPlayerbot.AutoEquipUpgradeLoot` | `true` | 是否在拾取战利品后自动装备更优物品 |
| `AiPlayerbot.EquipUpgradeThreshold` | `1.1`（即110%） | 装备升级阈值倍数，新物品分数需超过旧物品此倍数才替换 |
| `AiPlayerbot.LootRollLevel` | `2` | 战利品Roll行为：0=全部放弃，1=保守（需求→贪婪，贪婪→放弃），2=正常 |
| `AiPlayerbot.randomGearQualityLimit` | `3`（蓝装品质） | 随机 Bot 的初始装备品质上限（0=灰，1=白，2=绿，3=蓝，4=紫） |
| `AiPlayerbot.randomGearScoreLimit` | `0`（不限制） | 随机 Bot 的初始装备评分上限 |
| `AiPlayerbot.equipmentPersistence` | `false` | 是否启用装备持久化（保留已获得的好装备） |
| `AiPlayerbot.equipmentPersistenceLevel` | `80` | 装备持久化模式的最低等级要求 |
| `AiPlayerbot.randomGearLoweringChance` | `0.0`（即0%） | 装备品质降级概率 |

---

## 七、整体流程示意图

```
┌─────────────────────────────┐
│ 物品进入背包                  │
│（拾取/交易/系统生成）         │
└─────────────┬───────────────┘
              ▼
┌─────────────────────────────┐
│ EquipUpgradesAction::Execute│
│ 检查开关 + 遍历背包          │
└─────────────┬───────────────┘
              ▼
┌─────────────────────────────┐
│ ItemUsageValue::Calculate   │
│ 判断物品用途类别              │
└─────────────┬───────────────┘
              ▼
┌─────────────────────────────────────────┐
│ QueryItemUsageForEquip                   │
│ ├─ 职业/等级可用性检查                    │
│ ├─ 唯一装备冲突检查                       │
│ ├─ SetItemSetBonus(false) ⚠️禁用套装     │
│ ├─ SetOverflowPenalty(false) ⚠️禁用溢出  │
│ ├─ StatsWeightCalculator(新) → newScore  │
│ ├─ StatsWeightCalculator(旧) → oldScore  │
│ └─ newScore > oldScore × 1.1 ?          │
└─────────────────┬───────────────────────┘
                  ▼
    ┌─────────────┴─────────────┐
    │ ITEM_USAGE_EQUIP          │
    │ ITEM_USAGE_REPLACE        │  → EquipAction::EquipItem
    │ ITEM_USAGE_BAD_EQUIP      │
    └───────────────────────────┘
                  │
                  ▼
    ┌───────────────────────────────┐
    │ 实际装备                        │
    │ ├─ 武器双持/泰坦之握特殊处理     │
    │ ├─ 戒指/饰品双槽位智能选择      │
    │ ├─ 护甲子类型升级兼容检查        │
    │ └─ HandleAutoEquipItemSlotOpcode│
    └───────────────────────────────┘
```
