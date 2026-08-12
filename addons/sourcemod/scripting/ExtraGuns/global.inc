//========================================================================================
// 全局定义与变量
//========================================================================================

#define PLUGIN_VERSION "1.3"    // 1.2 -> 1.3 仓库重写

#define ammo_50AE_max 35
#define ammo_762mm_max 90
#define ammo_556mm_max 90
#define ammo_556mm_box_max 200
#define ammo_338mag_max 30
#define ammo_9mm_max 120        // type 6
#define ammo_buckshot_max 32    // type 7
#define ammo_45acp_max 100
#define ammo_357sig_max 52
#define ammo_57mm_max 100

#define ammo_50AE 1
#define ammo_762mm 2
#define ammo_556mm 3
#define ammo_556mm_box 4
#define ammo_338mag 5
#define ammo_9mm 6
#define ammo_buckshot 7
#define ammo_45acp 8
#define ammo_357sig 9
#define ammo_57mm 10

enum GunSlots
{
    Primary,
    Secondary,
    ExtraPrimary,
    ExtraSecondary
}

int WeaponsCount = 0;

int SlotStatus[MAXPLAYERS+1][GunSlots];
bool BlockDrop[MAXPLAYERS+1] = {false};

ConVar cvarIsEnabled;
ConVar cvarInterval;

Handle GunSlotTrie;

Handle TimerTask[MAXPLAYERS+1] = {INVALID_HANDLE};
Handle TimerTask2[MAXPLAYERS+1] = {INVALID_HANDLE};

// ---- DHook 弹药修复（CCSPlayer::Weapon_Equip，备弹"跟枪走"bug） ----
// g_iExtraAmmoOff：GameConfGetOffset 按平台键自动选择 windows/windows64
int g_iExtraAmmoOff;
Handle g_hWeaponEquip;
// Pre 阶段记录，Post 恢复（同帧，无并发）
int g_iPreClient;
int g_iPreOldRef;
int g_iPreAmmoType;
int g_iPreSnapshot;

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
