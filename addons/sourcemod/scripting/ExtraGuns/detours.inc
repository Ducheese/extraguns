//========================================================================================
// 备弹"跟枪走"修复（DHook: CCSPlayer::Weapon_Equip）
//
// 原理：装备步枪/手枪/刀时引擎自动 CSWeaponDrop 同槽旧枪，而 CSWeaponDrop 在"该弹种
// 无其他武器使用"时会把玩家全部备弹塞进旧枪实体的 m_iExtraPrimaryAmmo 并清零玩家池
// （弹种唯一性检查发生在新枪入列表之前，永远判定无同弹种）→ 备弹被旧枪带走。
// hook Pre 记录池值，Post 恢复池值 + 清零旧枪的 m_iExtraPrimaryAmmo，备弹不再丢失。
// 手动丢枪路径（CSWeaponDrop 直接调用）不受影响。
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

    delete gc;
}

void DisableAmmoFixDetour()
{
    if (g_hWeaponEquip != INVALID_HANDLE)
    {
        DHookDisableDetour(g_hWeaponEquip, false, OnWeaponEquip_Pre);
        DHookDisableDetour(g_hWeaponEquip, true, OnWeaponEquip_Post);
    }
}

// Weapon_Equip Pre：记录旧枪（同槽位）的弹种与池值快照
// 参数：ThisPointer_CBaseEntity → pThis=玩家索引；HookParamType_CBaseEntity → param1 自动转武器索引
public MRESReturn OnWeaponEquip_Pre(int client, Handle hReturn, Handle hParams)
{
    g_iPreClient = 0;

    if (client <= 0 || !IsValidClient(client, true) || IsFakeClient(client))
        return MRES_Ignored;

    int newWeapon = DHookGetParam(hParams, 1);
    if (newWeapon <= 0)
        return MRES_Ignored;

    char cls[32];
    GetEdictClassname(newWeapon, cls, sizeof(cls));
    int slot;
    if (!GetTrieValue(GunSlotTrie, cls, slot))    // 非扩展武器（刀/手雷/无trie）不处理
        return MRES_Ignored;

    // 找同槽位旧武器（m_hMyWeapons 遍历，Pre 时新枪尚未入列表，找到的就是会被 drop 的旧枪）
    int oldWeapon = -1;
    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w <= 0 || w == newWeapon || !IsValidEntity(w))
            continue;

        char wcls[32];
        GetEntityClassname(w, wcls, sizeof(wcls));
        int wslot;
        if (GetTrieValue(GunSlotTrie, wcls, wslot) && wslot == slot)
        {
            oldWeapon = w;
            break;
        }
    }
    if (oldWeapon <= 0)
        return MRES_Ignored;

    int ammoType = GetEntProp(oldWeapon, Prop_Data, "m_iPrimaryAmmoType");
    if (ammoType < 1 || ammoType > 10)
        return MRES_Ignored;

    g_iPreClient = client;
    g_iPreOldRef = EntIndexToEntRef(oldWeapon);
    g_iPreAmmoType = ammoType;
    g_iPreSnapshot = GetEntProp(client, Prop_Data, "m_iAmmo", 4, ammoType);

    return MRES_Ignored;
}

// Weapon_Equip Post：引擎已把备弹转进旧枪实体并清零池值，这里恢复并清掉枪里的隐藏弹药
public MRESReturn OnWeaponEquip_Post(int client, Handle hReturn, Handle hParams)
{
    if (g_iPreClient <= 0)
        return MRES_Ignored;
    int preClient = g_iPreClient;
    g_iPreClient = 0;

    int oldWeapon = EntRefToEntIndex(g_iPreOldRef);
    if (oldWeapon <= 0 || !IsValidEntity(oldWeapon))
        return MRES_Ignored;

    // 类名验证（实体索引可能被复用，不能当身份验证）
    char cls[32];
    GetEntityClassname(oldWeapon, cls, sizeof(cls));
    if (strncmp(cls, "weapon_", 7) != 0)
        return MRES_Ignored;

    // 恢复玩家备弹池（转移必然发生：弹种唯一性检查看不到即将入列表的新枪）
    SetEntProp(preClient, Prop_Data, "m_iAmmo", g_iPreSnapshot, 4, g_iPreAmmoType);

    // 清掉旧枪实体 m_iExtraPrimaryAmmo（普通 int 成员非网络 prop，用偏移写）
    SetEntData(oldWeapon, g_iExtraAmmoOff, 0, 4, true);

    return MRES_Ignored;
}
