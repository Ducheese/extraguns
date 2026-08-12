//========================================================================================
// 槽位系统：slot1/slot2 双击切换扩展武器，定时器判定双击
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
    }
    else
    {
        TimerTask2[client] = CreateTimer(GetConVarFloat(cvarInterval), Timer_AutoKill2, client);
    }
}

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

bool CheckWeaponExist(int client, int weapon)
{
    char WeaponName[32];
    GetEntityClassname(weapon, WeaponName, sizeof(WeaponName));

    // PrintToChatAll("WeaponName:%s", WeaponName);

    for (int i = 0; i < 48; i++)
    {
        int MyWeapons = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);      // 只要是不同类名，有缝就插入进去

        if (MyWeapons != -1)
        {
            char Myclassname[32];
            GetEntityClassname(MyWeapons, Myclassname, sizeof(Myclassname));

            // PrintToChatAll("Myclassname:%s", Myclassname);

            if (StrEqual(Myclassname, WeaponName, false))
                return true;
        }
    }

    return false;
}
