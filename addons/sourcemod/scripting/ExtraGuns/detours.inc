//========================================================================================
// DHook CCSPlayer::Weapon_Equip 修复双持导致的备弹消失
//========================================================================================

// Gamedata
int g_iExtraAmmoOff;        // m_iExtraPrimaryAmmo 偏移
Handle g_hWeaponEquip = INVALID_HANDLE;

// DHook
int g_iPreClient;           // Pre 快照玩家（Post 校验用）
int g_iPreCount;            // Pre 快照条数
int g_iPreRef[8];           // 快照武器 EntRef
int g_iPreAmmoType[8];      // 快照武器弹种
int g_iPrePool[8];          // 快照时玩家该弹种池值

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

    if (!DHookEnableDetour(g_hWeaponEquip, false, OnWeaponEquip_Pre))          // 
        SetFailState("[Extra Guns] Failed to enable Weapon_Equip pre detour");
    if (!DHookEnableDetour(g_hWeaponEquip, true, OnWeaponEquip_Post))          // 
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

// Pre：在引擎动手破坏之前，把"破坏前的现场"拍下来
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

// Post：对比快照进行后处理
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
