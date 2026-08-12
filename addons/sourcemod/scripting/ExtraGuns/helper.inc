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
