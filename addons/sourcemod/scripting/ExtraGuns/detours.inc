#if defined _extraguns_detours_included
#endinput
#endif
#define _extraguns_detours_included

//========================================================================================
// 备弹修复：DHook CCSPlayer::Weapon_Equip，修复强制双持导致的备弹消失
//
// 引擎事实（czero 实证）：
// - Weapon_Equip（cs_player.cpp:5971）体内先 CSWeaponDrop(旧枪)（5984）→ 备弹转移
//   （3101-3130：被丢枪弹种在列表里除旧枪外无人用 → SetExtraAmmoCount(池值) 塞旧枪
//   + SetAmmoCount(0) 清玩家池）→ 基类入武器列表
// - BumpWeapon 拾取（6111-6124）：新枪隐藏弹清零转进玩家池 → 装备中的枪隐藏弹恒为 0
//   （除非转移刚写入）
// - bug：强制双持时 BlockDrop 拦下丢枪（旧枪留在列表）但转移照常执行 → 备弹被转进
//   旧枪实体、玩家池清零 = 备弹消失
//
// 修复：detour Pre 快照所有槽位武器（EntRef/弹种/池值）；Post 时对每条快照——
//   旧枪已不在列表   → 真掉了 → 转移是原版行为（备弹跟枪走）→ 不干预
//   旧枪在列表       → 被 BlockDrop 拦截 → 若隐藏弹 > 0（= 转移错执行）→
//                      恢复玩家池值 + 清旧枪隐藏备弹
//
// 回调不读取 hParams（不用 DHookGetParam），一切从实体状态推断。
//========================================================================================

void PrepAmmoFixDetour()
{
    Handle gc = LoadGameConfigFile("extraguns.gamedata");
    if (gc == INVALID_HANDLE)
        SetFailState("[Extra Guns] Failed to load extraguns.gamedata");

    g_iExtraAmmoOff = GameConfGetOffset(gc, "ExtraAmmo");
    if (g_iExtraAmmoOff == -1)
        SetFailState("[Extra Guns] Failed to read ExtraAmmo offset");

    g_hWeaponEquip = DHookCreateDetour(Address_Null, CallConv_THISCALL, ReturnType_Void, ThisPointer_CBaseEntity);
    DHookSetFromConf(g_hWeaponEquip, gc, SDKConf_Signature, "Weapon_Equip");
    DHookAddParam(g_hWeaponEquip, HookParamType_CBaseEntity);

    if (!DHookEnableDetour(g_hWeaponEquip, false, OnWeaponEquip_Pre))
        SetFailState("[Extra Guns] Failed to enable Weapon_Equip pre detour");
    if (!DHookEnableDetour(g_hWeaponEquip, true, OnWeaponEquip_Post))
        SetFailState("[Extra Guns] Failed to enable Weapon_Equip post detour");

    PrintToServer("[EG] detour enabled, ExtraAmmoOff=%d", g_iExtraAmmoOff);

    delete gc;
}

void DisableAmmoFixDetour()
{
    if (g_hWeaponEquip == INVALID_HANDLE)
        return;
    DHookDisableDetour(g_hWeaponEquip, false, OnWeaponEquip_Pre);
    DHookDisableDetour(g_hWeaponEquip, true, OnWeaponEquip_Post);
    delete g_hWeaponEquip;
    g_hWeaponEquip = INVALID_HANDLE;
}

// Pre：Weapon_Equip 入口（CSWeaponDrop 尚未执行，旧枪还在列表、新枪未入列表）
// 快照玩家全部槽位武器（trie 查槽位）的 EntRef/弹种/池值
public MRESReturn OnWeaponEquip_Pre(int client, Handle hReturn, Handle hParams)
{
    if (!IsValidClient(client))
        return MRES_Ignored;

    g_iPreClient = client;
    g_iPreCount = 0;

    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w <= 0 || !IsValidEntity(w) || g_iPreCount >= 8)
            continue;

        char wcls[32];
        GetEntityClassname(w, wcls, sizeof(wcls));
        if (strncmp(wcls, "weapon_", 7) != 0)   // 防实体索引复用
            continue;
        int slot;
        if (!GetTrieValue(GunSlotTrie, wcls, slot))
            continue;

        int ammoType = GetEntProp(w, Prop_Data, "m_iPrimaryAmmoType");
        g_iPreRef[g_iPreCount] = EntIndexToEntRef(w);
        g_iPreAmmoType[g_iPreCount] = ammoType;
        g_iPrePool[g_iPreCount] = GetEntProp(client, Prop_Data, "m_iAmmo", 4, ammoType);
        PrintToServer("[EG] PRE client=%d wep=%s slot=%d ammoType=%d pool=%d",
            client, wcls, slot, ammoType, g_iPrePool[g_iPreCount]);
        g_iPreCount++;
    }
    PrintToServer("[EG] PRE done client=%d count=%d", client, g_iPreCount);
    return MRES_Ignored;
}

// Post：新枪已入列表、转移已发生。恢复被 BlockDrop 拦截的旧枪备弹
public MRESReturn OnWeaponEquip_Post(int client, Handle hReturn, Handle hParams)
{
    if (!IsValidClient(client) || client != g_iPreClient)
        return MRES_Ignored;

    for (int i = 0; i < g_iPreCount; i++)
    {
        int ent = EntRefToEntIndex(g_iPreRef[i]);
        if (ent <= 0 || !IsValidEntity(ent))
            continue;

        char wcls[32];
        GetEntityClassname(ent, wcls, sizeof(wcls));
        if (strncmp(wcls, "weapon_", 7) != 0)   // 索引被复用成别的实体
            continue;

        // 还在玩家列表？（被 BlockDrop 拦截 = 枪没真掉）
        bool inList = false;
        for (int j = 0; j < 48; j++)
        {
            if (GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", j) == ent)
            {
                inList = true;
                break;
            }
        }
        if (!inList)
        {
            PrintToServer("[EG] POST client=%d wep=%s NOT in list (real drop, skip)", client, wcls);
            continue;   // 真掉了 → 原版行为（备弹跟枪走，队友可捡到），不干预
        }

        // 在列表：装备中的枪隐藏弹恒为 0，> 0 即转移错执行 → 恢复
        int hidden = GetEntData(ent, g_iExtraAmmoOff, 4);
        if (hidden > 0)
        {
            PrintToServer("[EG] POST client=%d wep=%s hidden=%d -> restore pool=%d ammoType=%d",
                client, wcls, hidden, g_iPrePool[i], g_iPreAmmoType[i]);
            SetEntProp(client, Prop_Data, "m_iAmmo", g_iPrePool[i], 4, g_iPreAmmoType[i]);
            SetEntData(ent, g_iExtraAmmoOff, 0, 4, true);
        }
        else
            PrintToServer("[EG] POST client=%d wep=%s in list but hidden=0 (no restore)", client, wcls);
    }
    return MRES_Ignored;
}
