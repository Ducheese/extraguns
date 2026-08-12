//========================================================================================
// Extra Guns —— 双主武器/双副武器系统
//========================================================================================

#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <cstrike>
#include <dhooks>

#include "ExtraGuns/global"        // 全局定义与变量
#include "ExtraGuns/weaponlist"    // 武器名单（trie + 配置文件）
#include "ExtraGuns/ammo"          // 弹药购买
#include "ExtraGuns/slots"         // 槽位与双击切换
#include "ExtraGuns/sdkhooks"      // SDKHooks 跟踪
#include "ExtraGuns/detours"       // 拦截引擎逻辑（备弹跟枪走修复）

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

    HookConVarChange(cvarIsEnabled, CvarChange);

    HookEvent("player_death", Event_PlayerDeath);

    AddCommandListener(Command_BuyAmmo1, "buyammo1");      // 句号（购买primammo和secammo在CS_OnBuyCommand中处理）
    AddCommandListener(Command_BuyAmmo2, "buyammo2");      // 逗号

    AddCommandListener(Command_Slot1, "slot1");
    AddCommandListener(Command_Slot2, "slot2");

    SetGunSlotTrie();
    PrepAmmoFixDetour();
}

public void OnPluginEnd()
{
    DisableAmmoFixDetour();
    CloseGunSlotTrie();
}

public void CvarChange(ConVar cvar, const char[] oldValue, const char[] newValue)
{
    if (cvar == cvarIsEnabled)
    {
        if (StringToInt(newValue) == 0)
        {
            PrintToChatAll("\x04[Extra Guns]\x03 Plugin disable.");
        }
        if (StringToInt(newValue) == 1)
        {
            PrintToChatAll("\x04[Extra Guns]\x03 You can pick up an extra primary gun.");
        }
        else if (StringToInt(newValue) == 2)
        {
            PrintToChatAll("\x04[Extra Guns]\x03 You can pick up an extra secondary gun.");
        }
        else if (StringToInt(newValue) == 3)
        {
            PrintToChatAll("\x04[Extra Guns]\x03 You can pick up an extra primary and secondary gun.");
        }
    }
}

public void OnMapStart()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client))
            OnClientPutInServer(client);    // 补挂 SDKHooks（sm plugins reload 时已在服的玩家）

        SlotStatus[client][Primary] = 0;
        SlotStatus[client][Secondary] = 0;
        SlotStatus[client][ExtraPrimary] = 0;
        SlotStatus[client][ExtraSecondary] = 0;
    }
}
