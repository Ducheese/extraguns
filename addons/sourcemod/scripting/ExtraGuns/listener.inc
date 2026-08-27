//========================================================================================
// 武器切换交互拦截（基于 OnPlayerRunCmd 捕获客户端选枪并走原版 TimerTask 双击调度）
//========================================================================================

public Action OnPlayerRunCmd(int client, int &buttons, int &impulse, float vel[3], float angles[3], int &weapon, int &subtype, int &cmdnum, int &tickcount, int &seed, int mouse[2])
{
    if (!client || !IsPlayerAlive(client) || !ExtraEnabled[client] || !g_Enabled)
        return Plugin_Continue;

    if (weapon > 0)
    {
        CheckSlotStatus(client);

        // 1. 主武器槽 (Primary / ExtraPrimary)
        if (g_Enabled & 1)
        {
            int pri = SlotStatus[client][Primary];
            int extraPri = SlotStatus[client][ExtraPrimary];

            if (pri > 0 && extraPri > 0 && (weapon == pri || weapon == extraPri))
            {
                ExtraSlot1(client);
                return Plugin_Continue;
            }
        }

        // 2. 副武器槽 (Secondary / ExtraSecondary)
        if (g_Enabled & 2)
        {
            int sec = SlotStatus[client][Secondary];
            int extraSec = SlotStatus[client][ExtraSecondary];

            if (sec > 0 && extraSec > 0 && (weapon == sec || weapon == extraSec))
            {
                ExtraSlot2(client);
                return Plugin_Continue;
            }
        }
    }

    return Plugin_Continue;
}

void ExtraSlot1(int client)
{
    if (TimerTask[client] != INVALID_HANDLE)   // 连按用extra槽武器
    {
        CloseHandle(TimerTask[client]);
        TimerTask[client] = INVALID_HANDLE;

        PerformPrimarySwap(client);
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

        PerformSecondarySwap(client);
    }
    else
    {
        TimerTask2[client] = CreateTimer(GetConVarFloat(cvarInterval), Timer_AutoKill2, client);
    }
}

//========================================================================================
// sm_extraguns：切换插件功能 per-player 总开关（默认 0=关，1=启用全部功能）
//========================================================================================

public Action Command_ExtraGuns(int client, int args)
{
    if (!client) client = 1;

    if (!IsValidClient(client, false))
        return Plugin_Handled;

    char arg[8];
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
        RebuildSlotStatus(client);
        UpdateInventorySlots(client);
        PrintToChat(client, "\x04[Extra Guns]\x01 武器多持已开启，\x03双击数字键 1 或 2 \x01可切换扩展槽位武器");
    }
    else
    {
        PrintToChat(client, "\x04[Extra Guns]\x01 武器多持已关闭");
    }

    return Plugin_Handled;
}
