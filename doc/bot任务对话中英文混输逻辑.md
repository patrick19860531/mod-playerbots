# Playerbots 机器人任务对话中英文混输逻辑

## 一、概述

Bot 在执行任务相关操作（接任务、交任务、任务进度更新等）时，会通过多种方式向玩家报告进度。但这些消息**时有中文、时有英文**，原因是系统存在两层文本输出路径，且语言选择机制在翻译不完整时会回退到英文。

---

## 二、两层对话体系

### 第1层：TellMaster（对 Master 耳语）

**代码位置**：[TalkToQuestGiverAction.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/TalkToQuestGiverAction.cpp)

当 Bot 与任务 NPC 交互时，会将任务状态通过 `botAI->TellMaster(out)` 发送给 Master：

```cpp
// 第52-58行 - 任务状态文字，部分硬编码
switch (status)
{
case QUEST_STATUS_COMPLETE:
    isCompleted |= TurnInQuest(quest, questGiver, out);  // → 走数据库
    break;
case QUEST_STATUS_INCOMPLETE:
    out << "|cffff0000Incompleted|r";   // ← 硬编码英文，不走数据库
    break;
case QUEST_STATUS_NONE:
    out << "|cff00ff00Available|r";     // ← 硬编码英文，不走数据库
    break;
case QUEST_STATUS_FAILED:
    out << "|cffff0000Failed|r";        // ← 硬编码英文，不走数据库
    break;
}
out << ": " << chat->FormatQuest(quest);
botAI->TellMaster(out);
```

交付任务时（TurnInQuest），根据奖励数量调用不同的处理函数：

| 函数 | 场景 | 文本来源 |
|------|------|---------|
| `RewardNoItem()` | 无奖励物品 | `PlayerbotTextMgr::GetBotText("quest_status_completed", args)` — 数据库 |
| `RewardSingleItem()` | 单一奖励 | `PlayerbotTextMgr::GetBotText("quest_status_complete_single_reward", args)` — 数据库 |
| `RewardMultipleItem()` | 多选奖励 | 自动选择或 `"Choose reward: ..."` — 硬编码英文 |

接受任务时（[QuestAction.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/QuestAction.cpp) 第250行）：

```cpp
out << "Accepted " << chat->FormatQuest(quest);  // ← 硬编码英文
botAI->TellMaster(out);
```

### 第2层：Broadcast（频道广播）

**代码位置**：[BroadcastHelper.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Util/BroadcastHelper.cpp)

频道广播**全部走数据库多语言文本**，但受概率控制（不一定每次都发）。广播到公会、世界、综合频道。

| 广播函数 | 数据库文本键 | 触发时机 |
|---------|------------|---------|
| `BroadcastQuestAccepted()` | `broadcast_quest_accepted_generic` | 接任务时 |
| `BroadcastQuestUpdateAddKill()` | `broadcast_quest_update_add_kill_objective_progress` / `_completed` | 击杀目标进度更新 |
| `BroadcastQuestUpdateAddItem()` | `broadcast_quest_update_add_item_objective_progress` / `_completed` | 拾取物品进度更新 |
| `BroadcastQuestUpdateComplete()` | `broadcast_quest_update_complete` | 任务目标全部完成 |
| `BroadcastQuestTurnedIn()` | `broadcast_quest_turned_in` | 交付任务时 |

---

## 三、文本来源——数据库多语言表

### 3.1 表结构

**数据库表**：`ai_playerbot_texts`
**SQL 文件**：[`data/sql/playerbots/base/ai_playerbot_texts.sql`](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/data/sql/playerbots/base/ai_playerbot_texts.sql)

| 列名 | 含义 | 示例（`quest_status_completed`） |
|------|------|------|
| `name` | 文本键名 | `quest_status_completed` |
| `text` | **locale 0** — 英文（默认/回退） | `I have completed the quest %quest` |
| `text_loc1` | locale 1 — koKR（韩文） | 空 |
| `text_loc2` | locale 2 — frFR（法文） | `J'ai terminé la quête %quest` |
| `text_loc3` | locale 3 — deDE（德文） | `Ich habe die Quest %quest abgeschlossen.` |
| `text_loc4` | locale 4 — **zhCN（简体中文）** | `我已经完成了%quest任务！` |
| `text_loc5` | locale 5 — zhTW（繁体中文） | 空 |
| `text_loc6` | locale 6 — esES（西班牙文） | `He completado la mision %quest` |
| `text_loc7` | locale 7 — esMX（墨西哥） | 空 |
| `text_loc8` | locale 8 — ruRU（俄文） | 空 |

### 3.2 加载机制

**代码位置**：[PlayerbotTextMgr.cpp](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Mgr/Text/PlayerbotTextMgr.cpp)

```cpp
void PlayerbotTextMgr::LoadBotTexts()
{
    // 从 playerbots 数据库执行 PLAYERBOTS_SEL_TEXT 查询
    // 将每行存入 botTexts[name] 向量中
    // 同一个 name 可以有多条记录（用于随机选择不同说法）
}
```

`text_loc1` ~ `text_loc8` 分别对应 `MAX_LOCALES = 8` 个语言的翻译列。

---

## 四、语言选择机制

### 4.1 GetLocalePriority() — 统计在线玩家语言偏好

**代码位置**：[PlayerbotTextMgr.cpp 第192-205行](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Mgr/Text/PlayerbotTextMgr.cpp#L192-L205)

```cpp
uint32 PlayerbotTextMgr::GetLocalePriority()
{
    uint32 const activeSessions = sWorldSessionMgr->GetActiveSessionCount();
    if (!activeSessions)
    {
        ResetLocalePriority();  // 没人在线 → 归零
        return 0;               // 返回 locale 0（英文）
    }

    uint32 topLocale = 0;
    for (uint8 i = 0; i < MAX_LOCALES; ++i)
    {
        if (botTextLocalePriority[i] > botTextLocalePriority[topLocale])
            topLocale = i;      // 返回计数最高的语言
    }
    return topLocale;
}
```

### 4.2 AddLocalePriority() — 玩家登录时累加

**代码位置**：[PlayerbotMgr.cpp 第1652-1661行](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Bot/PlayerbotMgr.cpp#L1652-L1661)

```cpp
void PlayerbotMgr::OnPlayerLogin(Player* player)
{
    // 获取该玩家客户端所用语言
    LocaleConstant const databaseLocale = session->GetSessionDbLocaleIndex();
    LocaleConstant usedLocale = databaseLocale;
    if (usedLocale >= MAX_LOCALES)
        usedLocale = LOCALE_enUS;  // 越界则回退英文

    // 累加给优先计数器
    PlayerbotTextMgr::instance().AddLocalePriority(usedLocale);
}
```

### 4.3 GetBotText() — 取文本时的回退逻辑

**代码位置**：[PlayerbotTextMgr.cpp 第72-87行](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Mgr/Text/PlayerbotTextMgr.cpp#L72-L87)

```cpp
std::string PlayerbotTextMgr::GetBotText(std::string name)
{
    // 从同 name 的多条记录中随机选一条
    std::vector<BotTextEntry>& list = botTexts[name];
    BotTextEntry textEntry = list[urand(0, list.size() - 1)];

    // 优先用 topLocale 的翻译，如果为空则回退到 text[0]（英文）
    return !textEntry.m_text[GetLocalePriority()].empty()
                ? textEntry.m_text[GetLocalePriority()]
                : textEntry.m_text[0];  // ← 回退到英文！
}
```

---

## 五、中英文混合输出的根因分析

### 根因1：数据库翻译不完整

| 文本键 | 英文 (`text`) | 中文 (`text_loc4`) | 状态 |
|--------|-------------|-------------------|------|
| `quest_status_completed` | `I have completed the quest %quest` | `我已经完成了%quest任务！` | ✅ 有 |
| `quest_status_complete_single_reward` | `I have completed the quest %quest and received %item` | `我完成了%quest任务，拿到了%item！` | ✅ 有 |
| `quest_status_unable_to_complete` | `I am unable to turn in the quest %quest` | `我没法交%quest任务。` | ✅ 有 |
| `broadcast_quest_accepted_generic` | 多条，如 `I have just taken the %quest_link` | 多条，如 `我刚接了%quest_link任务。` | ✅ 有 |
| `broadcast_quest_turned_in` | 多条，如 `Yess, I have finally turned in the %quest_link` | 多条，如 `耶，终于完成了%quest_link任务，交掉了！` | ✅ 有 |
| `broadcast_quest_update_*` | 多条 | 多条 | ✅ 有 |
| `quest_status_incomplete` | `I have not completed the quest %quest` | `我还没完成%quest任务呢。` | ✅ 有 |
| `quest_status_available` | `Quest %quest available` | `%quest任务可以接了！` | ✅ 有 |
| `quest_status_failed` | `I have failed the quest %quest` | `我失败了%quest任务。` | ✅ 有 |
| **`string_unknown_area`** | `the middle of nowhere` | `荒无人烟之地` | ✅ 有 |
| — 其他非 quest 类文本 | 各异 | **很多为空** | ❌ 缺失 |

虽然 quest 相关的数据库文本大部分已翻译为中文，但仍有部分条目的 `text_loc4` 为空，此时会**回退到英文**。

### 根因2：代码中硬编码英文

这些地方的文本**完全不经过数据库**，直接写死在 C++ 代码中：

| 代码位置 | 硬编码文本 | 说明 |
|---------|----------|------|
| [TalkToQuestGiverAction.cpp:L54](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/TalkToQuestGiverAction.cpp#L54) | `"\|cffff0000Incompleted\|r"` | 任务未完成状态 |
| [TalkToQuestGiverAction.cpp:L57](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/TalkToQuestGiverAction.cpp#L57) | `"\|cff00ff00Available\|r"` | 任务可接状态 |
| [TalkToQuestGiverAction.cpp:L60](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/TalkToQuestGiverAction.cpp#L60) | `"\|cffff0000Failed\|r"` | 任务失败状态 |
| [QuestAction.cpp:L250](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/QuestAction.cpp#L250) | `"Accepted "` | 接受任务后的消息前缀 |
| [QuestAction.cpp:L254](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/QuestAction.cpp#L254) | `"Cannot accept"` | 无法接受任务 |
| [TalkToQuestGiverAction.cpp:L231](file:///f:/WOW/azerothcore/azerothcore-wotlk/modules/mod-playerbots/src/Ai/Base/Actions/TalkToQuestGiverAction.cpp#L231) | `"Choose reward: "` | 多选奖励提示 |

这些硬编码英文是造成**有时看到英文**的最主要原因：即使数据库中有完整的中文翻译，这些地方也不会使用数据库文本。

---

## 六、流程总图

```
玩家登录 → OnPlayerLogin()
              └─ PlayerbotTextMgr::AddLocalePriority(玩家客户端语言)
                     累计在线玩家语言计数

Bot 与任务 NPC 交互
    │
    ├─ QuestAction::AcceptQuest()
    │     ├─ out << "Accepted " + quest     ← 硬编码英文
    │     ├─ botAI->TellMaster(out)         ← 1. 耳语给Master
    │     └─ BroadcastHelper::BroadcastQuestAccepted()
    │           └─ PlayerbotTextMgr::GetBotText("broadcast_quest_accepted_generic")
    │                 ├─ GetLocalePriority() → 在线玩家最多语言
    │                 ├─ 该语言翻译非空 → 用翻译
    │                 └─ 该语言翻译为空 → 回退英文 ← 2. 频道广播
    │
    └─ TalkToQuestGiverAction::ProcessQuest()
          ├─ switch(status)
          │     ├─ COMPLETE    → 走数据库文本（可能回退英文）
          │     ├─ INCOMPLETE → 硬编码英文 "Incompleted"
          │     ├─ NONE       → 硬编码英文 "Available"
          │     └─ FAILED     → 硬编码英文 "Failed"
          └─ TurnInQuest()
                ├─ ...GetBotText("quest_status_completed")  ← 数据库文本
                └─ BroadcastHelper::BroadcastQuestTurnedIn()
                      └─ ...GetBotText("broadcast_quest_turned_in") ← 数据库文本
```

---

## 七、修正方向

如果想让所有 quest 对话统一为中文，需要从两方面入手：

### 方案 A：补全数据库翻译（治标）

查找 `ai_playerbot_texts` 表中所有 `text_loc4` 为空但 `text` 不为空的记录，补充对应的中文翻译。

### 方案 B：消除硬编码英文（治本）

将代码中的硬编码英文字符串改为走 `PlayerbotTextMgr`，例如：

**当前代码**（TalkToQuestGiverAction.cpp）：

```cpp
case QUEST_STATUS_INCOMPLETE:
    out << "|cffff0000Incompleted|r";
    break;
```

**建议修改为**：

```cpp
case QUEST_STATUS_INCOMPLETE:
    out << PlayerbotTextMgr::instance().GetBotText("quest_status_incomplete", args);
    break;
```

然后补全 `ai_playerbot_texts` 表中 `quest_status_incomplete` 等条目在各语言下的翻译（目前已存在对应的数据库条目如 `quest_status_incomplete` 等，可以直接使用）。

类似的，`"Accepted "`、`"Cannot accept"`、`"Choose reward: "` 等也可以新增数据库条目并走多语言机制。

### 涉及的数据库文本键（待确认是否已存在）

| 当前硬编码 | 建议新增/使用的数据库键 |
|-----------|---------------------|
| `"Accepted "` | `quest_accepted`（已存在：`我已经接下了%quest任务！`） |
| `"Cannot accept"` → 组合 | `quest_error_cant_take`（已存在：`我无法接受%quest。`） |
| `"\|cff...Incompleted\|r"` | `quest_status_incomplete`（已存在：`我还没完成%quest任务呢。`） |
| `"\|cff...Available\|r"` | `quest_status_available`（已存在：`%quest任务可以接了！`） |
| `"\|cff...Failed\|r"` | `quest_status_failed`（已存在：`我失败了%quest任务。`） |
| `"Choose reward: "` | 需新增条目 |
> **好消息**：上面列出的 5 个数据库键**已经存在且已有中文翻译**，只不过代码中并没有使用它们。

---

## 八、相关配置

| 配置项 | 默认值 | 说明 |
|--------|--------|------|
| `AiPlayerbot.EnableBroadcasts` | 见配置文件 | 全局开关，关闭后 bot 不再向频道广播任何消息 |
| `AiPlayerbot.BroadcastChanceMaxValue` | 见配置文件 | 随机广播的概率分母 |
| `AiPlayerbot.BroadcastChanceQuestAccepted` | 见配置文件 | 接任务时广播的概率 |
| `AiPlayerbot.BroadcastChanceQuestTurnedIn` | 见配置文件 | 交任务时广播的概率 |
| `AiPlayerbot.BroadcastChanceQuestUpdateObjectiveProgress` | 见配置文件 | 任务进度更新时广播的概率 |
| `AiPlayerbot.BroadcastChanceQuestUpdateObjectiveCompleted` | 见配置文件 | 任务目标完成时广播的概率 |
| `AiPlayerbot.BroadcastChanceQuestUpdateComplete` | 见配置文件 | 任务完全完成时广播的概率 |
