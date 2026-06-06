/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_GEARSCORECALCULATOR_H
#define _PLAYERBOT_GEARSCORECALCULATOR_H

#include "Player.h"
#include "StatsCollector.h"

/* 单手武器子类掩码：斧、锤、剑、匕首、拳套 */
#define ITEM_SUBCLASS_MASK_SINGLE_HAND                                                                        \
    ((1 << ITEM_SUBCLASS_WEAPON_AXE) | (1 << ITEM_SUBCLASS_WEAPON_MACE) | (1 << ITEM_SUBCLASS_WEAPON_SWORD) | \
     (1 << ITEM_SUBCLASS_WEAPON_DAGGER) | (1 << ITEM_SUBCLASS_WEAPON_FIST))

/* 属性溢出硬上限。当bot的某项属性已达到上限时，装备上的对应属性不再计入分数（溢出惩罚） */
enum StatsOverflowThreshold
{
    SPELL_HIT_OVERFLOW = 14,          /* 法术命中上限：14%（对83级首领满命中） */
    MELEE_HIT_OVERFLOW = 8,           /* 近战命中上限：8%（对83级首领满命中） */
    RANGED_HIT_OVERFLOW = 8,          /* 远程命中上限：8% */
    EXPERTISE_OVERFLOW = 26,          /* 精准上限：26 以消除首领躲闪+招架 */
    DEFENSE_OVERFLOW = 140,           /* 防御等级溢出值：140 */
    ARMOR_PENETRATION_OVERFLOW = 100  /* 破甲溢出上限：100%（满破） */
};

/*
 * 装备评分计算器 —— Bot装备比对与自动穿戴系统的核心引擎。
 *
 * 根据角色的职业、天赋判定角色类型（治疗/法系DPS/坦克/近战DPS/远程物理），
 * 对一件装备计算综合"权重分数"，分数越高代表装备越适合该Bot。
 *
 * 计算流程（7步）：
 *   1. StatsCollector 收集装备上的所有属性（含随机附魔）
 *   2. ApplyOverflowPenalty —— 属性溢出惩罚（命中/精准/防御/破甲超过硬上限时归零）
 *   3. GenerateWeights —— 生成该职业天赋的属性权重（基础权重 + 职业专有权重 + 天赋加成）
 *   4. CalculateItemTypePenalty —— 物品类型惩罚（双手武器、不匹配武器类型等降分）
 *   5. CalculateItemSetMod —— 套装奖励（每件已装备套装 +10%，首件额外 +5%）
 *   6. CalculateSocketBonus —— 插槽奖励（每个插槽 +3%）
 *   7. CalcMixedGearScore —— 品质/等级混合倍率（将物品等级和品质转化为最终倍率）
 *
 * 注意：在装备比对时（QueryItemUsageForEquip），第5步和第2步会被临时禁用，
 * 仅基于基础属性权重 + 物品类型惩罚 + 插槽奖励 + 品质/等级混合来比较。
 */
class StatsWeightCalculator
{
public:
    StatsWeightCalculator(Player* player);
    void Reset();
    float CalculateItem(uint32 itemId, int32 randomPropertyId = 0);
    float CalculateEnchant(uint32 enchantId);

    /* 启用/禁用溢出惩罚（装备比对时禁用，避免已有属性已满影响新装备判断） */
    void SetOverflowPenalty(bool apply) { enable_overflow_penalty_ = apply; }
    /* 启用/禁用套装奖励（装备比对时禁用，避免已装备多件套装影响单件新装备判断） */
    void SetItemSetBonus(bool apply) { enable_item_set_bonus_ = apply; }
    /* 启用/禁用品质/等级混合倍率 */
    void SetQualityBlend(bool apply) { enable_quality_blend_ = apply; }

    private:
    void GenerateWeights(Player* player);
    void GenerateBasicWeights(Player* player);
    void GenerateAdditionalWeights(Player* player);

    void CalculateRandomProperty(int32 randomPropertyId, uint32 itemId);
    void CalculateItemSetMod(Player* player, ItemTemplate const* proto);
    void CalculateSocketBonus(Player* player, ItemTemplate const* proto);

    void CalculateItemTypePenalty(ItemTemplate const* proto);

    bool NotBestArmorType(uint32 item_subclass_armor);

    void ApplyOverflowPenalty(Player* player);
    void ApplyWeightFinetune(Player* player);

private:
    Player* player_;
    CollectorType type_;                /* 角色类型（治疗/法系DPS/坦克/近战DPS/远程） */
    CollectorType hitOverflowType_;     /* 命中溢出检查使用的类型（邪DK/增强萨/潜行者使用法术命中上限） */
    std::unique_ptr<StatsCollector> collector_;
    uint8 cls;
    uint8 lvl;
    int tab;                            /* 当前天赋页 */
    bool enable_overflow_penalty_;
    bool enable_item_set_bonus_;
    bool enable_quality_blend_;

    float weight_;
    float stats_weights_[STATS_TYPE_MAX];  /* 各属性类型的权重系数 */
};

#endif
