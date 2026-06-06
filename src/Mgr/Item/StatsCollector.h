/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU AGPL v3 license, you may redistribute it
 * and/or modify it under version 3 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_STATSCOLLECTOR_H
#define _PLAYERBOT_STATSCOLLECTOR_H

#include "ItemTemplate.h"
#include "SpellInfo.h"

/* 装备统计属性类型枚举，共26种属性，涵盖基础属性、坦克/法系/治疗/物理DPS所需的所有属性 */
enum StatsType : uint8
{
    /* ---- 基础属性 ---- */
    STATS_TYPE_AGILITY = 0,      /* 敏捷 */
    STATS_TYPE_STRENGTH,         /* 力量 */
    STATS_TYPE_INTELLECT,        /* 智力 */
    STATS_TYPE_SPIRIT,           /* 精神 */
    STATS_TYPE_STAMINA,          /* 耐力 */
    STATS_TYPE_HIT,              /* 命中 */
    STATS_TYPE_CRIT,             /* 暴击 */
    STATS_TYPE_HASTE,            /* 急速 */
    /* ---- 坦克属性 ---- */
    STATS_TYPE_ARMOR,            /* 护甲 */
    STATS_TYPE_DEFENSE,          /* 防御 */
    STATS_TYPE_DODGE,            /* 躲闪 */
    STATS_TYPE_PARRY,            /* 招架 */
    STATS_TYPE_BLOCK_VALUE,      /* 格挡值 */
    STATS_TYPE_BLOCK_RATING,     /* 格挡等级 */
    STATS_TYPE_RESILIENCE,       /* 韧性 */
    STATS_TYPE_HEALTH_REGENERATION, /* 生命回复 */
    /* ---- 法系DPS属性 ---- */
    STATS_TYPE_SPELL_POWER,      /* 法术强度 */
    STATS_TYPE_SPELL_PENETRATION,/* 法术穿透 */
    /* ---- 治疗属性 ---- */
    STATS_TYPE_HEAL_POWER,       /* 治疗强度 */
    STATS_TYPE_MANA_REGENERATION,/* 法力回复 */
    /* ---- 物理DPS属性 ---- */
    STATS_TYPE_ATTACK_POWER,     /* 攻击强度(AP) */
    STATS_TYPE_ARMOR_PENETRATION,/* 破甲 */
    STATS_TYPE_EXPERTISE,        /* 精准 */
    /* ---- 武器基础属性 ---- */
    STATS_TYPE_MELEE_DPS,        /* 近战武器DPS */
    STATS_TYPE_RANGED_DPS,       /* 远程武器DPS */
    /* ---- 未识别属性归入此项 ---- */
    STATS_TYPE_BONUS,            /* 奖励属性（无法识别的属性统一归入） */
    STATS_TYPE_MAX = 26
};

/* 角色类型位掩码，用于判断Bot属于哪种职能定位（可组合） */
enum CollectorType : uint8
{
    MELEE_DMG = 1,    /* 近战DPS */
    MELEE_TANK = 2,   /* 坦克 */
    RANGED = 4,       /* 远程物理 */
    SPELL_DMG = 8,    /* 法系DPS */
    SPELL_HEAL = 16,  /* 治疗 */
    MELEE = MELEE_DMG | MELEE_TANK,  /* 近战（DPS或坦克） */
    SPELL = SPELL_DMG | SPELL_HEAL   /* 施法者（DPS或治疗） */
};

class StatsCollector
{
public:
    StatsCollector(CollectorType type, int32 cls = -1);
    StatsCollector(StatsCollector& stats) = default;
    void Reset();
    void CollectItemStats(ItemTemplate const* proto);
    void CollectSpellStats(uint32 spellId, float multiplier = 1.0f, int32 spellCooldown = -1);
    void CollectEnchantStats(SpellItemEnchantmentEntry const* enchant, uint32 default_enchant_amount = 0);
    bool CanBeTriggeredByType(SpellInfo const* spellInfo, uint32 procFlags, bool strict = true);
    bool CheckSpellValidation(uint32 spellFamilyName, flag96 spelFalimyFlags, bool strict = true);

public:
    float stats[STATS_TYPE_MAX];

private:
    void CollectByItemStatType(uint32 itemStatType, int32 val);
    bool SpecialSpellFilter(uint32 spellId);
    bool SpecialEnchantFilter(uint32 enchantSpellId);

    void HandleApplyAura(const SpellEffectInfo& effectInfo, float multiplier, bool canNextTrigger,
                         uint32 triggerCooldown);
    float AverageValue(const SpellEffectInfo& effectInfo);

private:
    CollectorType type_;
    uint32 cls_;
};

#endif
