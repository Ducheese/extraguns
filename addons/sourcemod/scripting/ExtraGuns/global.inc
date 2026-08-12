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
    Primary = 0,        // 主武器主槽
    Secondary = 1,      // 副武器主槽
    ExtraPrimary = 2,   // 主武器扩展槽
    ExtraSecondary = 3  // 副武器扩展槽
}

int WeaponsCount = 0;                   // 配置解析计数（weaponlist.inc 使用）
int SlotStatus[MAXPLAYERS+1][GunSlots]; // 玩家各槽位当前武器实体索引
bool BlockDrop[MAXPLAYERS+1] = {false}; // 强制双持时拦下一次引擎丢枪

ConVar cvarIsEnabled;
ConVar cvarInterval;

Handle GunSlotTrie = INVALID_HANDLE;    // weapon_xxx → 1(主)/2(副)

Handle TimerTask[MAXPLAYERS+1] = {INVALID_HANDLE};   // 主武器双击计时
Handle TimerTask2[MAXPLAYERS+1] = {INVALID_HANDLE};  // 副武器双击计时

// DHook 备弹修复（detours.inc 使用）
int g_iExtraAmmoOff;        // m_iExtraPrimaryAmmo 偏移（gamedata ExtraAmmo）
Handle g_hWeaponEquip = INVALID_HANDLE;
int g_iPreClient;           // Pre 快照玩家（Post 校验用）
int g_iPreCount;            // Pre 快照条数
int g_iPreRef[8];           // 快照武器 EntRef
int g_iPreAmmoType[8];      // 快照武器弹种
int g_iPrePool[8];          // 快照时玩家该弹种池值

stock bool IsValidClient(int client, bool bAlive = false)
{
    return (client >= 1 && client <= MaxClients && IsClientInGame(client) && !IsClientSourceTV(client) && (!bAlive || IsPlayerAlive(client)));
}

stock int IsClientInBuyZone(int client)
{
    return GetEntProp(client, Prop_Send, "m_bInBuyZone");
}
