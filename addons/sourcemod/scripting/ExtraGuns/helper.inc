//========================================================================================
// STOCK
//========================================================================================

stock bool IsValidClient(int client, bool bAlive = false)
{
    return (client >= 1 && client <= MaxClients && IsClientInGame(client) && !IsClientSourceTV(client) && (!bAlive || IsPlayerAlive(client)));
}

stock bool IsValidPlayerWeapon(int client, int weapon)
{
    if (!IsValidClient(client, false) || weapon <= 0 || !IsValidEntity(weapon))
        return false;

    char weaponClass[32];
    GetEntityClassname(weapon, weaponClass, sizeof(weaponClass));
    if (strncmp(weaponClass, "weapon_", 7) != 0)
        return false;

    for (int i = 0; i < 48; i++)
    {
        if (GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i) == weapon)
            return true;
    }

    return false;
}

stock int IsClientInBuyZone(int client)
{
    return GetEntProp(client, Prop_Send, "m_bInBuyZone");
}

//========================================================================================
// TIMER
//========================================================================================

public Action Timer_AutoKill(Handle timer, int client)
{
    KillTimer(timer);
    TimerTask[client] = INVALID_HANDLE;

    char WeaponName[30];
    GetEdictClassname(SlotStatus[client][Primary], WeaponName, sizeof(WeaponName));
    FakeClientCommand(client, "use %s", WeaponName);

    return Plugin_Continue;
}

public Action Timer_AutoKill2(Handle timer, int client)
{
    KillTimer(timer);
    TimerTask2[client] = INVALID_HANDLE;

    char WeaponName[30];
    GetEdictClassname(SlotStatus[client][Secondary], WeaponName, sizeof(WeaponName));
    FakeClientCommand(client, "use %s", WeaponName);

    return Plugin_Continue;
}

// 校验式记账兜底：双满槽捡新枪时先 OnWeaponEquip 后 OnWeaponDrop，哪个槽被丢出去不确定，
// 延迟 0.1s 补写。回调内校验——窗口内可能已死亡/断开/丢枪/换图，武器已不在玩家列表则不写，
// 避免脏索引写进（可能已重连玩家的）记账
public Action Timer_UpdateSlotStatus(Handle timer, int data)
{
    KillTimer(timer);

    int client = data & 0xFFFF;
    int weapon = data >> 16;

    if (!IsValidPlayerWeapon(client, weapon))
        return Plugin_Continue;

    SlotStatus[client][ExtraPrimary] = weapon;

    return Plugin_Continue;
}

public Action Timer_UpdateSlotStatus2(Handle timer, int data)
{
    KillTimer(timer);

    int client = data & 0xFFFF;
    int weapon = data >> 16;

    if (!IsValidPlayerWeapon(client, weapon))
        return Plugin_Continue;

    SlotStatus[client][ExtraSecondary] = weapon;

    return Plugin_Continue;
}

//========================================================================================
// 所有槽位的有效性验证
//========================================================================================

// 互换两把枪在 m_hMyWeapons 列表中的位置——记账（SlotStatus）互换时同步调用，
// 保证引擎列表顺序与记账恒一致：
//   引擎 Weapon_GetSlot 找列表第一把 = 记账 Primary → 买枪替换的对象可预期
//   滚轮 invnext 按列表循环 = 记账顺序 → 双击互换后两组都能切到
void SwapListPositions(int client, int gunA, int gunB)
{
    int idxA = -1;
    int idxB = -1;
    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w == gunA)
            idxA = i;
        else if (w == gunB)
            idxB = i;
    }
    if (idxA == -1 || idxB == -1)
        return;
    SetEntPropEnt(client, Prop_Data, "m_hMyWeapons", gunB, idxA);
    SetEntPropEnt(client, Prop_Data, "m_hMyWeapons", gunA, idxB);
}

// 装备完成后（detours DHook Post 调用）列表对齐记账。
// 为什么不在 SDKHook OnWeaponEquip 做：SDKHook_WeaponEquip = vtable pre hook（SM extension.cpp:756），
// 在 CCSPlayer::Weapon_Equip（cs_player.cpp:5971）入口触发，新枪还没入 m_hMyWeapons
// （入列表在 6002 基类调用链 basecombatcharacter.cpp:2062）→ SwapListPositions 静默失败。
// DHook Post 在函数返回后触发，新枪必在列表 → 这里把记账主枪挪到同槽列表第一把，
// 保证引擎视角（列表序）与记账一致：捡枪后新枪在前、买枪掉记账主枪（= 双击后手上这把）。
void AlignListWithAccounting(int client)
{
    AlignPair(client, SlotStatus[client][Primary], SlotStatus[client][ExtraPrimary]);
    AlignPair(client, SlotStatus[client][Secondary], SlotStatus[client][ExtraSecondary]);
}

void AlignPair(int client, int main, int extra)
{
    if (main <= 0 || extra <= 0)
        return;
    int idxMain = -1;
    int idxExtra = -1;
    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w == main)
            idxMain = i;
        else if (w == extra)
            idxExtra = i;
    }
    if (idxMain > idxExtra)    // 记账主枪排在列表后面 → 互换
    {
        SetEntPropEnt(client, Prop_Data, "m_hMyWeapons", main, idxExtra);
        SetEntPropEnt(client, Prop_Data, "m_hMyWeapons", extra, idxMain);
    }
}

// 购买时设的 BlockDrop 防残留：买枪被引擎拒绝（钱不够等）不会触发 DropRifle，
// 若不清掉，下次玩家手动丢枪会被误拦
public Action Timer_ResetBlockDrop(Handle timer, int client)
{
    if (BlockDrop[client])
        BlockDrop[client] = false;
    return Plugin_Continue;
}

// 重建四槽记账：开启 sm_extraguns 时调用（开启前买的枪因开关检查没记账，SlotStatus 全空）。
// 按引擎武器列表（m_hMyWeapons）顺序遍历：列表靠前 = 主槽、靠后 = 扩展槽
// （与 AlignListWithAccounting 的"记账主枪在列表第一把"语义一致）。
// 同槽超过两把时多余的枪不记（双持上限两把，场景外）。
void RebuildSlotStatus(int client)
{
    SlotStatus[client][Primary] = 0;
    SlotStatus[client][Secondary] = 0;
    SlotStatus[client][ExtraPrimary] = 0;
    SlotStatus[client][ExtraSecondary] = 0;

    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w <= 0 || !IsValidEntity(w))
            continue;

        char WeaponName[30];
        GetEdictClassname(w, WeaponName, sizeof(WeaponName));

        int WeaponSlot;
        if (!GetTrieValue(GunSlotTrie, WeaponName, WeaponSlot))
            continue;

        if (WeaponSlot == 1)
        {
            if (!SlotStatus[client][Primary])
                SlotStatus[client][Primary] = w;
            else if (!SlotStatus[client][ExtraPrimary])
                SlotStatus[client][ExtraPrimary] = w;
        }
        else
        {
            if (!SlotStatus[client][Secondary])
                SlotStatus[client][Secondary] = w;
            else if (!SlotStatus[client][ExtraSecondary])
                SlotStatus[client][ExtraSecondary] = w;
        }
    }
}

// 玩家武器列表（m_hMyWeapons）是否已持有指定 classname 的武器
// （独立于 SlotStatus 记账——开启前买的枪也能命中）
bool HasWeaponClass(int client, const char[] classname)
{
    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w <= 0 || !IsValidEntity(w))
            continue;

        char name[32];
        GetEdictClassname(w, name, sizeof(name));
        if (StrEqual(name, classname))
            return true;
    }
    return false;
}

void CheckSlotStatus(int client)
{
    // 检测实体有效性
    if (SlotStatus[client][Primary] && !IsValidEntity(SlotStatus[client][Primary]))
    {
        SlotStatus[client][Primary] = 0;
    }
    if (SlotStatus[client][Secondary] && !IsValidEntity(SlotStatus[client][Secondary]))
    {
        SlotStatus[client][Secondary] = 0;
    }
    if (SlotStatus[client][ExtraPrimary] && !IsValidEntity(SlotStatus[client][ExtraPrimary]))
    {
        SlotStatus[client][ExtraPrimary] = 0;
    }
    if (SlotStatus[client][ExtraSecondary] && !IsValidEntity(SlotStatus[client][ExtraSecondary]))
    {
        SlotStatus[client][ExtraSecondary] = 0;
    }

    // 偶尔会有两个槽位实体重复的bug
    if (SlotStatus[client][ExtraPrimary] && SlotStatus[client][ExtraPrimary] == SlotStatus[client][Primary])
    {
        SlotStatus[client][ExtraPrimary] = 0;
    }
    if (SlotStatus[client][ExtraSecondary] && SlotStatus[client][ExtraSecondary] == SlotStatus[client][Secondary])
    {
        SlotStatus[client][ExtraSecondary] = 0;
    }
}
