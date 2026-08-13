//========================================================================================
// 双击切换扩展武器交互
//========================================================================================

public Action Command_Slot1(int client, const char[] command, int args)
{
    if (!client) client = 1;

    if (!ExtraEnabled[client])    // per-player 未启用 → 原版
        return Plugin_Continue;

    if (!IsValidClient(client, true))
        return Plugin_Continue;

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

    if (!ExtraEnabled[client])    // per-player 未启用 → 原版
        return Plugin_Continue;

    if (!IsValidClient(client, true))
        return Plugin_Continue;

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

//========================================================================================
// 滚轮循环切换四把枪（invnext 滚轮下 / invprev 滚轮上）
// 顺序：pri → extrapri → sec → extrasec，空槽跳过，刀/雷在两端被循环吞掉
//========================================================================================

public Action Command_WheelNext(int client, const char[] command, int args)
{
    if (!client) client = 1;

    if (!IsValidClient(client, true))
        return Plugin_Continue;

    if (GetConVarInt(cvarIsEnabled) == 0)
        return Plugin_Continue;

    if (!ExtraEnabled[client])    // per-player 未启用 → 放行原版
        return Plugin_Continue;

    WheelCycleTo(client, 1);

    return Plugin_Handled;
}

public Action Command_WheelPrev(int client, const char[] command, int args)
{
    if (!client) client = 1;

    if (!IsValidClient(client, true))
        return Plugin_Continue;

    if (GetConVarInt(cvarIsEnabled) == 0)
        return Plugin_Continue;

    if (!ExtraEnabled[client])    // per-player 未启用 → 放行原版
        return Plugin_Continue;

    WheelCycleTo(client, -1);

    return Plugin_Handled;
}

// sm_extraguns：切换插件功能 per-player 总开关（默认 0=关，1=启用全部功能）
public Action Command_ExtraGuns(int client, int args)
{
    if (!client) client = 1;

    if (!IsValidClient(client, false))
        return Plugin_Handled;

    char arg[4];
    if (args >= 1 && GetCmdArg(1, arg, sizeof(arg)))    // 带参数 0/1 显式设置
    {
        int val = StringToInt(arg);
        if (val == 0 || val == 1)
            ExtraEnabled[client] = (val == 1);
    }
    else    // 无参数切换
    {
        ExtraEnabled[client] = !ExtraEnabled[client];
    }

    if (ExtraEnabled[client])
    {
        RebuildSlotStatus(client);    // 开启前买的枪没记账，补重建，否则滚轮/买弹找不到目标
        PrintToChat(client, "\x04[Extra Guns]\x03 插件功能已开启");
    }
    else
    {
        PrintToChat(client, "\x04[Extra Guns]\x03 插件功能已关闭");
    }

    return Plugin_Handled;
}

// dir = +1 滚轮下（下一把）/ -1 滚轮上（上一把）
void WheelCycleTo(int client, int dir)
{
    CheckSlotStatus(client);

    int active = GetEntPropEnt(client, Prop_Data, "m_hActiveWeapon");

    // 当前武器在循环中的位置；不在四把中（刀/雷/空手）→ -1
    int idx = -1;
    for (int i = 0; i < 4; i++)
    {
        if (SlotStatus[client][g_WheelOrder[i]] == active)
        {
            idx = i;
            break;
        }
    }

    // 伪位置：循环内 = idx；循环外（刀/雷）滚轮下从第一把前开始、滚轮上从最后一把后开始
    int pos = (idx == -1) ? (dir == 1 ? -1 : 4) : idx;

    int target = 0;
    for (int step = 1; step <= 4; step++)
    {
        int i = pos + dir * step;
        while (i < 0) i += 4;
        while (i >= 4) i -= 4;

        target = SlotStatus[client][g_WheelOrder[i]];
        if (target != 0)
            break;
    }

    // 全空（不该发生）或只有当前这一把 → 吞掉，阻止原版切到刀/雷
    if (target == 0 || target == active)
        return;

    char WeaponName[30];
    GetEdictClassname(target, WeaponName, sizeof(WeaponName));
    FakeClientCommand(client, "use %s", WeaponName);
}
