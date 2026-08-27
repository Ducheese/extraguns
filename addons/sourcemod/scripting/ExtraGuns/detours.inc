//========================================================================================
// DHook CCSPlayer::Weapon_Equip 修复双持导致的备弹消失
//========================================================================================

// Gamedata
int g_iExtraAmmoOff;        // m_iExtraPrimaryAmmo 偏移
Handle g_hWeaponEquip = INVALID_HANDLE;

//========================================================================================
// 地址准备
//========================================================================================

void PrepAmmoFixDetour()
{
    Handle gc = LoadGameConfigFile(GAMEDATA);
    if (gc == INVALID_HANDLE)
        SetFailState("[Extra Guns] Failed to load gamedata for extraguns");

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

//========================================================================================
// 拦截修改
//
// Weapon_Equip(新枪) 第 5971 行——捡枪/换枪都汇聚到这里：
//
// void CCSPlayer::Weapon_Equip( CBaseCombatWeapon *pWeapon )          // :5971
// {
//     if ( pCSWeapon->GetSlot() == 步枪 || 手枪 || 刀 )                // :5977
//     {
//         CBaseCombatWeapon *pDropWeapon = Weapon_GetSlot( 同槽 );    // :5981 找同槽旧枪
//         if ( pDropWeapon )
//             CSWeaponDrop( pDropWeapon, false, true );               // :5984 ★ 丢旧枪
//     }
//     ...
//     pCSWeapon->SetOwnerEntity( this );                              // :5999 ★★ 新枪入列表
//     BaseClass::Weapon_Equip( pWeapon );                             // :6002 装备完成
// }
//
// 注意 5984 和 5999 的顺序：先丢旧枪、后挂新枪。
//
// CSWeaponDrop(旧枪) 第 3059 行——丢枪时转移备弹：
//
// int iAmmoIndex = pCSWeapon->GetPrimaryAmmoType();                   // :3101 旧枪的弹种
// bool bAmmoTypeInUse = false;
// for ( i=0; i<MAX_WEAPONS; ++i )                                     // :3110 遍历玩家武器
//     if ( 其他武器 && 其他武器弹种 == iAmmoIndex )
//         bAmmoTypeInUse = true;                                      // :3115 有同弹种就不转移
//
// if ( !bAmmoTypeInUse )                                              // :3121 ★ 判定
// {
//     int iAmmoToDrop = GetAmmoCount( iAmmoIndex );                   // :3123 读玩家池
//     pCSWeapon->SetExtraAmmoCount( iAmmoToDrop );                    // :3126 塞进旧枪隐藏属性
//     SetAmmoCount( 0, iAmmoIndex );                                  // :3129 清零玩家池
// }
//
// bug 的根源就在时序：3110 行遍历玩家武器列表检查"有没有同弹种"时，新枪还没执行 5999 行的入列表
// 所以检查必然看不到新枪，bAmmoTypeInUse 永远是 false → 玩家全部备弹被塞进旧枪带走。同弹种捡第二把枪，两把枪的备弹全没。
//========================================================================================

#define MAX_PRE_WEAPONS 8

// Pre 快照（单份全局即可）
int g_iPreCount;            // 快照条数
int g_iPreAmmoType[MAX_PRE_WEAPONS]; // 快照武器弹种
int g_iPrePool[MAX_PRE_WEAPONS];     // Pre 时玩家该弹种池值
int g_iPreHidden[MAX_PRE_WEAPONS];   // Pre 时该枪藏弹

// Pre：引擎动手前拍快照（不读 hParams，一切从实体状态推断）
public MRESReturn OnWeaponEquip_Pre(int client, Handle hReturn, Handle hParams)
{
    g_iPreCount = 0;    // 先清快照：无效玩家提前 return 也不残留旧值

    if (!IsValidClient(client, true))
        return MRES_Ignored;

    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w <= 0 || !IsValidEntity(w))
            continue;

        char wcls[32];
        GetEntityClassname(w, wcls, sizeof(wcls));
        if (strncmp(wcls, "weapon_", 7) != 0)   // 防实体索引复用
            continue;
        int slot;
        if (!GetTrieValue(GunSlotTrie, wcls, slot))
            continue;

        int ammoType = GetEntProp(w, Prop_Data, "m_iPrimaryAmmoType");
        if (ammoType <= 0)
            continue;
        if (g_iPreCount >= MAX_PRE_WEAPONS)
            break;

        g_iPreAmmoType[g_iPreCount] = ammoType;
        g_iPrePool[g_iPreCount] = GetEntProp(client, Prop_Data, "m_iAmmo", 4, ammoType);
        g_iPreHidden[g_iPreCount] = GetEntData(w, g_iExtraAmmoOff, 4);
        g_iPreCount++;
    }

    return MRES_Ignored;
}

// Post：Weapon_Equip 执行完毕（转移已发生、新枪已入列表）。
// 对玩家列表里"隐藏弹 > 0"的枪统一处理：池 = 隐藏弹 + 清枪藏弹。
// 隐藏弹 > 0 的来源只有两类：
//   ① 被 BlockDrop 拦截的旧枪（枪没真掉但转移照常执行，藏弹 = 被转走的玩家原池）
//      转移是全量（3126 塞全部备弹）→ 池 = 隐藏弹 = 恢复玩家备弹
//   ② 强制双持捡起的新枪：BumpWeapon 的"藏弹进池"因枪已有主而短路，藏弹仍在枪里
//      引擎 BumpWeapon 本就会做 SetAmmoCount(枪藏弹)（6112）→ 池 = 隐藏弹 = 补做
// 正常持有的枪隐藏弹恒为 0（BumpWeapon 已清）→ 跳过；真掉的枪不在列表 → 跳过（备弹跟枪走是原版行为）。
// 回调不读取 hParams（不用 DHookGetParam），一切从实体状态推断。
public MRESReturn OnWeaponEquip_Post(int client, Handle hReturn, Handle hParams)
{
    if (!IsValidClient(client, true))
        return MRES_Ignored;

    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w <= 0 || !IsValidEntity(w))
            continue;

        char wcls[32];
        GetEntityClassname(w, wcls, sizeof(wcls));
        if (strncmp(wcls, "weapon_", 7) != 0)   // 防实体索引复用
            continue;
        int slot;
        if (!GetTrieValue(GunSlotTrie, wcls, slot))
            continue;

        int hidden = GetEntData(w, g_iExtraAmmoOff, 4);
        if (hidden > 0)
        {
            int ammoType = GetEntProp(w, Prop_Data, "m_iPrimaryAmmoType");
            if (ammoType <= 0)
                continue;
            // 累加而非覆盖：同弹种多把枪同时挂藏弹（转移 90 + 捡的 famas 藏弹 50）时，
            // 覆盖会丢掉先处理那把枪的恢复值（90 被 50 冲掉）
            int pool = GetEntProp(client, Prop_Data, "m_iAmmo", 4, ammoType);
            SetEntProp(client, Prop_Data, "m_iAmmo", pool + hidden, 4, ammoType);
            SetEntData(w, g_iExtraAmmoOff, 0, 4, true);
        }
    }

    // 快照恢复（总量守恒法，见修复原理）：必须在上面循环之后——
    // 上面恢复后池可能已 = 应有量，快照对比无差异则不动，避免重复恢复
    RestorePreSnapshot(client);

    // 延期到 DHook Post 执行：此时引擎 BaseClass::Weapon_Equip 已完全返回，
    // 统一调用 UpdateInventorySlots（内含前后去重 DeduplicateInventory + 单轨单武器维护）
    UpdateInventorySlots(client);

    return MRES_Ignored;
}

// 快照恢复：按弹种聚合 Pre 时点的应有总量（池 + Σ藏弹），对比当前池——
// 池 < 应有量 = 转移②覆盖造成的丢失 → 池 = 应有量 + 清该弹种在列枪的藏弹。
// 快照是每次 Weapon_Equip 重拍的，用完即弃，无残留问题。
void RestorePreSnapshot(int client)
{
    for (int a = 0; a < g_iPreCount; a++)
    {
        // 同弹种多枪合并（去重，池只取一次）
        bool dup = false;
        for (int b = 0; b < a; b++)
        {
            if (g_iPreAmmoType[b] == g_iPreAmmoType[a])
            {
                dup = true;
                break;
            }
        }
        if (dup)
            continue;

        int t = g_iPreAmmoType[a];
        int expect = g_iPrePool[a];    // Pre 时玩家池（同弹种记录相同）
        for (int c = 0; c < g_iPreCount; c++)
        {
            if (g_iPreAmmoType[c] == t)
                expect += g_iPreHidden[c];    // Σ该弹种在列枪藏弹
        }

        int pool = GetEntProp(client, Prop_Data, "m_iAmmo", 4, t);
        if (pool < expect)    // 池少于应有量 = 转移覆盖丢失
        {
            SetEntProp(client, Prop_Data, "m_iAmmo", expect, 4, t);

            // 清该弹种所有在列枪的藏弹（恢复后池已含这部分，不清的话下次 Pre 总量会翻倍）
            for (int i = 0; i < 48; i++)
            {
                int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
                if (!IsValidPlayerWeapon(client, w))
                    continue;
                if (GetEntProp(w, Prop_Data, "m_iPrimaryAmmoType") == t)
                    SetEntData(w, g_iExtraAmmoOff, 0, 4, true);
            }
        }
    }
}
