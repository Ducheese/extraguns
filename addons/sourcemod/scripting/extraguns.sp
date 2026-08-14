//========================================================================================
//========================================================================================

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <cstrike>
#include <dhooks>

#include "ExtraGuns/global"        // 全局定义与变量
#include "ExtraGuns/gunslottrie"   // GunSlotTrie 决定
#include "ExtraGuns/helper"        // 工具函数
#include "ExtraGuns/sdkhooks"      // 钩子（核心逻辑，能捡起第二把武器、且不会丢第一把武器）
#include "ExtraGuns/listener"      // 监听玩家行为（交互改善）
#include "ExtraGuns/buyammo"       // 买弹（SDKCall 引擎一夹语义）
#include "ExtraGuns/detours"       // 源码级拦截（修复备弹丢失问题）

//========================================================================================
//========================================================================================

public Plugin myinfo =
{
    name = "Extra Guns",
    author = "Blodia+Ducheese",
    description = "Allows players to carry extra guns",
    version = PLUGIN_VERSION,
    url = "https://forums.alliedmods.net/showthread.php?t=134345"
}

public void OnPluginStart()
{
    CreateConVar("sm_extraguns_version", PLUGIN_VERSION, "Extra Guns version", FCVAR_PROTECTED);
    cvarIsEnabled = CreateConVar("sm_extraguns_enable", "3", "0 disables plugin, 1 allows extra primary only, 2 allows extra secondary only, 3 allows extra primary and secondary", FCVAR_NOTIFY, true, 0.0, true, 3.0);
    cvarInterval = CreateConVar("sm_extraguns_interval", "0.3", "double-tap time interval", FCVAR_NOTIFY, true, 0.0, true, 1.0);

    g_Enabled = GetConVarInt(cvarIsEnabled);    // 缓存槽位配置

    HookConVarChange(cvarIsEnabled, CvarChange);

    RegConsoleCmd("sm_extraguns", Command_ExtraGuns, "武器多持切换开关");

    HookEvent("player_death", Event_PlayerDeath);

    AddCommandListener(Command_Slot1, "slot1");
    AddCommandListener(Command_Slot2, "slot2");

    AddCommandListener(Command_WheelNext, "invnext");
    AddCommandListener(Command_WheelPrev, "invprev");

    AddCommandListener(Command_BuyAmmo1, "buyammo1");
    AddCommandListener(Command_BuyAmmo2, "buyammo2");

    SetGunSlotTrie();
    PrepAmmoFixDetour();
    PrepAmmoSDKCalls();
}

public void OnPluginEnd()
{
    CloseGunSlotTrie();
    DisableAmmoFixDetour();
    CloseAmmoSDKCalls();
}

public void CvarChange(ConVar cvar, const char[] oldValue, const char[] newValue)
{
    if (cvar == cvarIsEnabled)
    {
        g_Enabled = StringToInt(newValue);    // 同步缓存

        if (g_Enabled == 0)
        {
            PrintToChatAll("\x04[Extra Guns]\x03 Plugin disable.");
        }
        if (g_Enabled == 1)
        {
            PrintToChatAll("\x04[Extra Guns]\x03 You can pick up an extra primary gun.");
        }
        else if (g_Enabled == 2)
        {
            PrintToChatAll("\x04[Extra Guns]\x03 You can pick up an extra secondary gun.");
        }
        else if (g_Enabled == 3)
        {
            PrintToChatAll("\x04[Extra Guns]\x03 You can pick up an extra primary and secondary gun.");
        }
    }
}

public void OnMapStart()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        SlotStatus[client][Primary] = 0;
        SlotStatus[client][Secondary] = 0;
        SlotStatus[client][ExtraPrimary] = 0;
        SlotStatus[client][ExtraSecondary] = 0;
        BlockDrop[client] = false;
    }
}
