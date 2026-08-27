//========================================================================================
// STOCK
//========================================================================================

stock bool IsValidClient(int client, bool bAlive = false)
{
    return (client >= 1 && client <= MaxClients && IsClientInGame(client) && !IsClientSourceTV(client) && (!bAlive || IsPlayerAlive(client)));
}

stock bool IsValidPlayerWeapon(int client, int weapon)
{
    if (!IsValidClient(client, false) || weapon <= 0 || !IsValidEntity(weapon))
        return false;

    char weaponClass[32];
    GetEntityClassname(weapon, weaponClass, sizeof(weaponClass));
    if (strncmp(weaponClass, "weapon_", 7) != 0)
        return false;

    for (int i = 0; i < 48; i++)
    {
        if (GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i) == weapon)
            return true;
    }

    return false;
}

stock int IsClientInBuyZone(int client)
{
    return GetEntProp(client, Prop_Send, "m_bInBuyZone");
}

//========================================================================================
// 单轨背包管理与去重
//========================================================================================

void DeduplicateInventory(int client)
{
    if (!IsValidClient(client, false))
        return;

    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w <= 0 || !IsValidEntity(w))
        {
            if (w != -1)
                SetEntPropEnt(client, Prop_Data, "m_hMyWeapons", -1, i);
            continue;
        }

        // 检查前面是否已经出现过相同的实体
        for (int j = 0; j < i; j++)
        {
            if (GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", j) == w)
            {
                // 发现重复实体，只保留首位，后续位置清空为 -1
                SetEntPropEnt(client, Prop_Data, "m_hMyWeapons", -1, i);
                break;
            }
        }
    }
}

void HideWeaponFromInventory(int client, int weapon)
{
    if (weapon <= 0 || !IsValidEntity(weapon))
        return;

    for (int i = 0; i < 48; i++)
    {
        if (GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i) == weapon)
        {
            SetEntPropEnt(client, Prop_Data, "m_hMyWeapons", -1, i);
        }
    }
}

void ShowWeaponInInventory(int client, int weapon)
{
    if (weapon <= 0 || !IsValidEntity(weapon))
        return;

    for (int i = 0; i < 48; i++)
    {
        if (GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i) == weapon)
            return;
    }

    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w <= 0 || !IsValidEntity(w))
        {
            SetEntPropEnt(client, Prop_Data, "m_hMyWeapons", weapon, i);
            break;
        }
    }
}

void UpdateInventorySlots(int client)
{
    // 1. 前置去重：扫 m_hMyWeapons[48]，清理引擎插入造成的重复实体
    DeduplicateInventory(client);

    // 2. 将主手武器放入列表，副手隐藏
    if (SlotStatus[client][Primary] > 0)
        ShowWeaponInInventory(client, SlotStatus[client][Primary]);
    if (SlotStatus[client][ExtraPrimary] > 0)
        HideWeaponFromInventory(client, SlotStatus[client][ExtraPrimary]);

    if (SlotStatus[client][Secondary] > 0)
        ShowWeaponInInventory(client, SlotStatus[client][Secondary]);
    if (SlotStatus[client][ExtraSecondary] > 0)
        HideWeaponFromInventory(client, SlotStatus[client][ExtraSecondary]);

    // 3. 后置去重：确保列表绝对干净单轨
    DeduplicateInventory(client);

    // 4. 发射换枪广播（供 UI 菜单等实时刷新）
    if (g_hFwdSlotsChanged != null && IsValidClient(client, false))
    {
        Call_StartForward(g_hFwdSlotsChanged);
        Call_PushCell(client);
        Call_Finish();
    }
}

void PerformPrimarySwap(int client)
{
    int pri = SlotStatus[client][Primary];
    int extraPri = SlotStatus[client][ExtraPrimary];

    if (pri <= 0 || extraPri <= 0)
        return;

    // 1. 将需要手持的武器放入 m_hMyWeapons，不需要的移出
    HideWeaponFromInventory(client, pri);
    ShowWeaponInInventory(client, extraPri);

    // 2. 记账互换
    SlotStatus[client][Primary] = extraPri;
    SlotStatus[client][ExtraPrimary] = pri;

    // 3. 触发原生切枪与 Draw 拔枪动画
    char WeaponName[30];
    GetEdictClassname(extraPri, WeaponName, sizeof(WeaponName));
    FakeClientCommand(client, "use %s", WeaponName);

    UpdateInventorySlots(client);
}

void PerformSecondarySwap(int client)
{
    int sec = SlotStatus[client][Secondary];
    int extraSec = SlotStatus[client][ExtraSecondary];

    if (sec <= 0 || extraSec <= 0)
        return;

    HideWeaponFromInventory(client, sec);
    ShowWeaponInInventory(client, extraSec);

    SlotStatus[client][Secondary] = extraSec;
    SlotStatus[client][ExtraSecondary] = sec;

    char WeaponName[30];
    GetEdictClassname(extraSec, WeaponName, sizeof(WeaponName));
    FakeClientCommand(client, "use %s", WeaponName);

    UpdateInventorySlots(client);
}

//========================================================================================
// TIMER
//========================================================================================

public Action Timer_AutoKill(Handle timer, int client)
{
    KillTimer(timer);
    TimerTask[client] = INVALID_HANDLE;

    if (IsValidClient(client, true))
    {
        int pri = SlotStatus[client][Primary];
        if (pri > 0 && IsValidEntity(pri))
        {
            char WeaponName[30];
            GetEdictClassname(pri, WeaponName, sizeof(WeaponName));
            FakeClientCommand(client, "use %s", WeaponName);
        }
    }

    return Plugin_Continue;
}

public Action Timer_AutoKill2(Handle timer, int client)
{
    KillTimer(timer);
    TimerTask2[client] = INVALID_HANDLE;

    if (IsValidClient(client, true))
    {
        int sec = SlotStatus[client][Secondary];
        if (sec > 0 && IsValidEntity(sec))
        {
            char WeaponName[30];
            GetEdictClassname(sec, WeaponName, sizeof(WeaponName));
            FakeClientCommand(client, "use %s", WeaponName);
        }
    }

    return Plugin_Continue;
}

// 校验式记账兜底：双满槽捡新枪时先 OnWeaponEquip 后 OnWeaponDrop，哪个槽被丢出去不确定，
// 延迟 0.1s 补写。
public Action Timer_UpdateSlotStatus(Handle timer, int data)
{
    KillTimer(timer);

    int client = data & 0xFFFF;
    int weapon = data >> 16;

    if (!IsValidPlayerWeapon(client, weapon))
        return Plugin_Continue;

    SlotStatus[client][ExtraPrimary] = weapon;
    UpdateInventorySlots(client);

    return Plugin_Continue;
}

public Action Timer_UpdateSlotStatus2(Handle timer, int data)
{
    KillTimer(timer);

    int client = data & 0xFFFF;
    int weapon = data >> 16;

    if (!IsValidPlayerWeapon(client, weapon))
        return Plugin_Continue;

    SlotStatus[client][ExtraSecondary] = weapon;
    UpdateInventorySlots(client);

    return Plugin_Continue;
}

// 购买时设的 BlockDrop 防残留：买枪被引擎拒绝（钱不够等）不会触发 DropRifle，
// 若不清掉，下次玩家手动丢枪会被误拦
public Action Timer_ResetBlockDrop(Handle timer, int client)
{
    if (BlockDrop[client])
        BlockDrop[client] = false;
    return Plugin_Continue;
}

// 重建四槽记账：开启 sm_extraguns 时调用
void RebuildSlotStatus(int client)
{
    SlotStatus[client][Primary] = 0;
    SlotStatus[client][Secondary] = 0;
    SlotStatus[client][ExtraPrimary] = 0;
    SlotStatus[client][ExtraSecondary] = 0;

    DeduplicateInventory(client);

    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w <= 0 || !IsValidEntity(w))
            continue;

        char WeaponName[30];
        GetEdictClassname(w, WeaponName, sizeof(WeaponName));

        int WeaponSlot;
        if (!GetTrieValue(GunSlotTrie, WeaponName, WeaponSlot))
            continue;

        if (WeaponSlot == 1)
        {
            if (!SlotStatus[client][Primary])
                SlotStatus[client][Primary] = w;
            else if (!SlotStatus[client][ExtraPrimary])
                SlotStatus[client][ExtraPrimary] = w;
        }
        else
        {
            if (!SlotStatus[client][Secondary])
                SlotStatus[client][Secondary] = w;
            else if (!SlotStatus[client][ExtraSecondary])
                SlotStatus[client][ExtraSecondary] = w;
        }
    }

    UpdateInventorySlots(client);
}

// 玩家是否已持有指定 classname 的武器（全量检查：含 SlotStatus 隐藏武器 + m_hMyWeapons 列表，避免同名重复拾取）
bool HasWeaponClass(int client, const char[] classname)
{
    if (!IsValidClient(client, false))
        return false;

    char name[32];

    // 1. 全量检查 SlotStatus 记账（包含隐藏在 Extra 槽位的武器）
    for (int s = 0; s < 4; s++)
    {
        int w = SlotStatus[client][s];
        if (w > 0 && IsValidEntity(w))
        {
            GetEdictClassname(w, name, sizeof(name));
            if (StrEqual(name, classname))
                return true;
        }
    }

    // 2. 检查 m_hMyWeapons 列表（涵盖刀、雷、C4 等其他槽位武器）
    for (int i = 0; i < 48; i++)
    {
        int w = GetEntPropEnt(client, Prop_Data, "m_hMyWeapons", i);
        if (w <= 0 || !IsValidEntity(w))
            continue;

        GetEdictClassname(w, name, sizeof(name));
        if (StrEqual(name, classname))
            return true;
    }

    return false;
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
