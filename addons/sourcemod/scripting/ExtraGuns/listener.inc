//========================================================================================
// 双击切换扩展武器交互
//========================================================================================

public Action Command_Slot1(int client, const char[] command, int args)
{
    if (!client) client = 1;

    if (GetConVarInt(cvarIsEnabled) == 0 || GetConVarInt(cvarIsEnabled) == 2)
        return Plugin_Continue;

    if (!SlotStatus[client][ExtraPrimary])    // 如果扩展武器槽为空，则按照原版
        return Plugin_Continue;

    if (SlotStatus[client][ExtraPrimary] == GetEntPropEnt(client, Prop_Data, "m_hActiveWeapon"))    // 目的是只要双击，就一定会切换
    {
        int entity1 = SlotStatus[client][Primary];
        int entity2 = SlotStatus[client][ExtraPrimary];

        SlotStatus[client][Primary] = entity2;
        SlotStatus[client][ExtraPrimary] = entity1;

        SwapListPositions(client, entity1, entity2);    // 列表跟随记账
    }

    ExtraSlot1(client);

    return Plugin_Handled;
}

public Action Command_Slot2(int client, const char[] command, int args)
{
    if (!client) client = 1;

    if (GetConVarInt(cvarIsEnabled) == 0 || GetConVarInt(cvarIsEnabled) == 1)
        return Plugin_Continue;

    if (!SlotStatus[client][ExtraSecondary])
        return Plugin_Continue;

    if (SlotStatus[client][ExtraSecondary] == GetEntPropEnt(client, Prop_Data, "m_hActiveWeapon"))
    {
        int entity1 = SlotStatus[client][Secondary];
        int entity2 = SlotStatus[client][ExtraSecondary];

        SlotStatus[client][Secondary] = entity2;
        SlotStatus[client][ExtraSecondary] = entity1;

        SwapListPositions(client, entity1, entity2);    // 列表跟随记账
    }

    ExtraSlot2(client);

    return Plugin_Handled;
}

void ExtraSlot1(int client)
{
    if (TimerTask[client] != INVALID_HANDLE)   // 连按用extra槽武器，并且extra和非extra交替位置
    {
        CloseHandle(TimerTask[client]);
        TimerTask[client] = INVALID_HANDLE;

        char WeaponName[30];
        GetEdictClassname(SlotStatus[client][ExtraPrimary], WeaponName, sizeof(WeaponName));
        FakeClientCommand(client, "use %s", WeaponName);

        int entity1 = SlotStatus[client][Primary];
        int entity2 = SlotStatus[client][ExtraPrimary];

        SlotStatus[client][Primary] = entity2;
        SlotStatus[client][ExtraPrimary] = entity1;

        SwapListPositions(client, entity1, entity2);    // 列表跟随记账
    }
    else
    {
        TimerTask[client] = CreateTimer(GetConVarFloat(cvarInterval), Timer_AutoKill, client);
    }
}

void ExtraSlot2(int client)
{
    if (TimerTask2[client] != INVALID_HANDLE)
    {
        CloseHandle(TimerTask2[client]);
        TimerTask2[client] = INVALID_HANDLE;

        char WeaponName[30];
        GetEdictClassname(SlotStatus[client][ExtraSecondary], WeaponName, sizeof(WeaponName));
        FakeClientCommand(client, "use %s", WeaponName);

        int entity1 = SlotStatus[client][Secondary];
        int entity2 = SlotStatus[client][ExtraSecondary];

        SlotStatus[client][Secondary] = entity2;
        SlotStatus[client][ExtraSecondary] = entity1;

        SwapListPositions(client, entity1, entity2);    // 列表跟随记账
    }
    else
    {
        TimerTask2[client] = CreateTimer(GetConVarFloat(cvarInterval), Timer_AutoKill2, client);
    }
}
