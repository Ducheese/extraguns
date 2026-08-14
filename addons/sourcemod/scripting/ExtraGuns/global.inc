//========================================================================================
// HANDLES & VARIABLES 1.2版就有的部分
//========================================================================================

#define PLUGIN_VERSION    "1.3"
#define GAMEDATA          "extraguns.gamedata"

enum GunSlots
{
    Primary = 0,        // 主武器主槽
    Secondary = 1,      // 副武器主槽
    ExtraPrimary = 2,   // 主武器扩展槽
    ExtraSecondary = 3  // 副武器扩展槽
}

int WeaponsCount = 0;                      // 配置解析计数（weaponlist.inc 使用）

int SlotStatus[MAXPLAYERS+1][GunSlots];    // 玩家各槽位当前武器实体索引
bool BlockDrop[MAXPLAYERS+1] = {false};    // 强制双持时拦下一次引擎丢枪

ConVar cvarIsEnabled;
ConVar cvarInterval;

int g_Enabled;    // cvarIsEnabled 缓存（位掩码：bit0=主槽扩展、bit1=副槽扩展）

Handle GunSlotTrie = INVALID_HANDLE;       // 1(主)/2(副)

Handle TimerTask[MAXPLAYERS+1] = {INVALID_HANDLE};      // 主武器双击计时
Handle TimerTask2[MAXPLAYERS+1] = {INVALID_HANDLE};     // 副武器双击计时

// 滚轮循环切换顺序（主 → 主扩展 → 副 → 副扩展）
GunSlots g_WheelOrder[4] = { Primary, ExtraPrimary, Secondary, ExtraSecondary };

// 插件功能 per-player 开关
bool ExtraEnabled[MAXPLAYERS+1] = {false};    // 默认关，sm_extraguns 切换
