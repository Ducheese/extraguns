//========================================================================================
// STOCK
//========================================================================================

stock bool IsValidClient(int client, bool bAlive = false)
{
    return (client >= 1 && client <= MaxClients && IsClientInGame(client) && !IsClientSourceTV(client) && (!bAlive || IsPlayerAlive(client)));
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

public Action Timer_UpdateSlotStatus(Handle timer, int data)
{
    KillTimer(timer);

    int client = data & 0xFFFF;
    int weapon = data >> 16;

    SlotStatus[client][ExtraPrimary] = weapon;

    return Plugin_Continue;
}

public Action Timer_UpdateSlotStatus2(Handle timer, int data)
{
    KillTimer(timer);

    int client = data & 0xFFFF;
    int weapon = data >> 16;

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
