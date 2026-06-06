/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_ITEMUSAGEVALUE_H
#define _PLAYERBOT_ITEMUSAGEVALUE_H

#include "NamedObjectContext.h"
#include "Value.h"

class Item;
class Player;
class PlayerbotAI;

struct ItemTemplate;

/* 
 * 物品用途枚举 —— Bot对所有物品的分类判定结果。
 * 决定了物品是直接装备、替换现有装备、分解、出售还是留作他用。
 */
enum ItemUsage : uint32
{
    ITEM_USAGE_NONE = 0,         /* 无用：不处理（放弃/不拾取） */
    ITEM_USAGE_EQUIP = 1,        /* 装备：槽位为空，直接装备 */
    ITEM_USAGE_REPLACE = 2,      /* 替换：新装备分数 > 旧装备 × 阈值(默认1.1)，替换更好 */
    ITEM_USAGE_BAD_EQUIP = 3,    /* 可装备但比当前差：可装备但评分不够替换 */
    ITEM_USAGE_BROKEN_EQUIP = 4, /* 紧急替换：旧装备损坏(耐久为0)，新装备完好 */
    ITEM_USAGE_QUEST = 5,        /* 任务物品：需要用于完成任务的物品 */
    ITEM_USAGE_SKILL = 6,        /* 专业技能：用于提升技能等级（购买更多） */
    ITEM_USAGE_USE = 7,          /* 使用：消耗品如食物/药水/弹药等 */
    ITEM_USAGE_GUILD_TASK = 8,   /* 公会任务：公会任务所需物品 */
    ITEM_USAGE_DISENCHANT = 9,   /* 分解：适合附魔分解（灵魂绑定且有足够附魔等级） */
    ITEM_USAGE_AH = 10,          /* 拍卖行：可出售的正常品质物品 */
    ITEM_USAGE_KEEP = 11,        /* 保留：已有一定储备，暂不需要更多 */
    ITEM_USAGE_VENDOR = 12,      /* 商店出售：灵魂绑定物品出售给NPC */
    ITEM_USAGE_AMMO = 13         /* 弹药：需要购买更多弹药 */
};

/*
 * 物品用途判定类 —— 装备比对与自动穿戴系统的核心决策组件。
 *
 * 工作流程：
 *   Calculate() 方法遍历所有可能的物品用途类别：
 *     1. 技能/配方/专业用途检查
 *     2. 消耗品（食物/药水/弹药）检查
 *     3. QueryItemUsageForEquip() —— 核心装备比对（见下方注释）
 *     4. 附魔分解检查
 *     5. 任务物品检查
 *     6. 拍卖/商店出售检查
 *
 * QueryItemUsageForEquip() 核心逻辑：
 *   - 创建一个临时的 StatsWeightCalculator，禁用套装奖励和溢出惩罚
 *     （避免已装备套装/已满属性影响单件新装备的判断）
 *   - 计算新物品分数与旧物品分数，通过 equipUpgradeThreshold（默认 1.1）阈值比较
 *   - 空槽位 → ITEM_USAGE_EQUIP
 *   - 新分数 > 旧分数 × 阈值 → ITEM_USAGE_REPLACE
 *   - 分数不够 → ITEM_USAGE_BAD_EQUIP
 *   - 旧装备损坏新装备完好 → ITEM_USAGE_BROKEN_EQUIP
 *   - 唯一装备已穿戴 → ITEM_USAGE_NONE
 *   - 戒指/饰品/武器双槽位：检查两边，选择最优替换方案
 *   - 护甲子类型比较：仅当新装备护甲类型 ≥ 旧装备时才允许替换（板>锁>皮>布）
 */
class ItemUsageValue : public CalculatedValue<ItemUsage>, public Qualified
{
public:
    ItemUsageValue(PlayerbotAI* botAI, std::string const name = "item usage") : CalculatedValue<ItemUsage>(botAI, name)
    {
    }

    ItemUsage Calculate() override;

private:
    ItemUsage QueryItemUsageForEquip(ItemTemplate const* proto, int32 randomPropertyId = 0);
    uint32 GetSmallestBagSize();
    bool IsItemUsefulForQuest(Player* player, ItemTemplate const* proto);
    bool IsItemNeededForSkill(ItemTemplate const* proto);
    bool IsItemUsefulForSkill(ItemTemplate const* proto);
    bool IsItemNeededForUsefullSpell(ItemTemplate const* proto, bool checkAllReagents = false);
    bool HasItemsNeededForSpell(uint32 spellId, ItemTemplate const* proto);
    Item* CurrentItem(ItemTemplate const* proto);
    float CurrentStacks(ItemTemplate const* proto);
    float BetterStacks(ItemTemplate const* proto, std::string const usageType = "");

public:
    static std::vector<uint32> SpellsUsingItem(uint32 itemId, Player* bot);
    static bool SpellGivesSkillUp(uint32 spellId, Player* bot);

    static std::string const GetConsumableType(ItemTemplate const* proto, bool hasMana);
};

#endif
