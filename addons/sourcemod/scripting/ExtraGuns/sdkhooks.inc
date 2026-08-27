//========================================================================================
// EVENT HOOK
//========================================================================================

public void Event_PlayerDeath(Handle event, const char[] menu, bool dontBroadcast)
{
    int client = GetClientOfUserId(GetEventInt(event, "userid"));

    if (TimerTask[client] != INVALID_HANDLE)
    {
        KillTimer(TimerTask[client]);
        TimerTask[client] = INVALID_HANDLE;
    }
    if (TimerTask2[client] != INVALID_HANDLE)
    {
        KillTimer(TimerTask2[client]);
        TimerTask2[client] = INVALID_HANDLE;
    }

    SlotStatus[client][Primary] = 0;
    SlotStatus[client][Secondary] = 0;
    SlotStatus[client][ExtraPrimary] = 0;
    SlotStatus[client][ExtraSecondary] = 0;
    BlockDrop[client] = false;
}

//========================================================================================
// SDKHOOK
//========================================================================================

public void OnClientPutInServer(int client)
{
    SDKHook(client, SDKHook_WeaponDrop, OnWeaponDrop);
    SDKHook(client, SDKHook_WeaponCanUse, OnWeaponCanUse);
    SDKHook(client, SDKHook_WeaponEquip, OnWeaponEquip);
}

// 断开清理：ExtraEnabled 保留会让重连玩家"开着扩展但记账全空"→ 滚轮被吞掉（target=0 阻止原版）；
// 双击计时残留会打到断开玩家。与 sm plugins reload 的语义一致：新会话默认关。
public void OnClientDisconnect(int client)
{
    if (TimerTask[client] != INVALID_HANDLE)
    {
        KillTimer(TimerTask[client]);
        TimerTask[client] = INVALID_HANDLE;
    }
    if (TimerTask2[client] != INVALID_HANDLE)
    {
        KillTimer(TimerTask2[client]);
        TimerTask2[client] = INVALID_HANDLE;
    }

    ExtraEnabled[client] = false;
    SlotStatus[client][Primary] = 0;
    SlotStatus[client][Secondary] = 0;
    SlotStatus[client][ExtraPrimary] = 0;
    SlotStatus[client][ExtraSecondary] = 0;
    BlockDrop[client] = false;
}

// keep track of the players current weapons as they equip them.
public Action OnWeaponEquip(int client, int weapon)
{
    if (!ExtraEnabled[client]) return Plugin_Continue;    // per-player 未启用 → 原版
    if (!g_Enabled || !IsValidClient(client, true) || IsFakeClient(client)) return Plugin_Continue;

    char WeaponName[30];
    GetEdictClassname(weapon, WeaponName, sizeof(WeaponName));

    int WeaponSlot;
    if (GetTrieValue(GunSlotTrie, WeaponName, WeaponSlot))
    {
        CheckSlotStatus(client);

        if (WeaponSlot == 1)
        {
            if (!SlotStatus[client][Primary])             // Primary空
            {
                SlotStatus[client][Primary] = weapon;
            }
            else if (!SlotStatus[client][ExtraPrimary])   // Primary非空，ExtraPrimary空，新武器放到Primary槽
            {
                SlotStatus[client][ExtraPrimary] = SlotStatus[client][Primary];
                SlotStatus[client][Primary] = weapon;
            }
            else                 // 先OnWeaponEquip，后OnWeaponDrop，问题是哪个槽被丢出去不确定
            {
                int data = (weapon << 16) | client;
                CreateTimer(0.1, Timer_UpdateSlotStatus, data);
            }
        }
        else
        {
            if (!SlotStatus[client][Secondary])
            {
                SlotStatus[client][Secondary] = weapon;
            }
            else if (!SlotStatus[client][ExtraSecondary])
            {
                SlotStatus[client][ExtraSecondary] = SlotStatus[client][Secondary];
                SlotStatus[client][Secondary] = weapon;
            }
            else
            {
                int data = (weapon << 16) | client;
                CreateTimer(0.1, Timer_UpdateSlotStatus2, data);
            }
        }
    }

    return Plugin_Continue;
}

// checks whether a player can pick up a weapon they are touching.
// EquipPlayerWeapon forces the player to equip the weapon causing them to drop their old weapon for that slot.
// only EquipPlayerWeapon if they have an empty slot.
public Action OnWeaponCanUse(int client, int weapon)    // 接触到地上的武器时就会反复执行
{
    if (!ExtraEnabled[client]) return Plugin_Continue;    // per-player 未启用 → 原版
    if (!g_Enabled || !IsValidClient(client, true) || IsFakeClient(client)) return Plugin_Continue;

    char WeaponName[30];
    GetEdictClassname(weapon, WeaponName, sizeof(WeaponName));

    int WeaponSlot;
    if (GetTrieValue(GunSlotTrie, WeaponName, WeaponSlot))
    {
        // 已有同种武器 → 不捡第二把（补弹请用 buyammo）
        if (HasWeaponClass(client, WeaponName))
            return Plugin_Handled;

        CheckSlotStatus(client);

        if (WeaponSlot == 1)
        {
            if (g_Enabled & 1)    // 主武器有扩展，或者双扩展
            {
                // 恰好一把主武器 → 强制双持；全空放行原版；两把也放行
                if ((SlotStatus[client][Primary] != 0) != (SlotStatus[client][ExtraPrimary] != 0))
                {
                    BlockDrop[client] = true;
                    EquipPlayerWeapon(client, weapon);    // 强制装备函数
                    FakeClientCommand(client, "use %s", WeaponName);
                }
            }
        }
        else
        {
            if (g_Enabled & 2)    // 副武器有扩展
            {
                // 恰好一把副武器 → 强制双持；全空放行原版；两把也放行
                if ((SlotStatus[client][Secondary] != 0) != (SlotStatus[client][ExtraSecondary] != 0))
                {
                    BlockDrop[client] = true;
                    EquipPlayerWeapon(client, weapon);
                    FakeClientCommand(client, "use %s", WeaponName);
                }
            }
        }
    }

    return Plugin_Continue;
}

// keep track of the players current weapons as they drop them.
public Action OnWeaponDrop(int client, int weapon)         // 在丢武器的时候更新数组
{
    if (!ExtraEnabled[client]) return Plugin_Continue;    // per-player 未启用 → 原版
    if (!g_Enabled || !IsValidClient(client, true) || IsFakeClient(client)) return Plugin_Continue;

    // block players dropping their old weapons after being forced to pick up new ones with EquipPlayerWeapon.
    if (BlockDrop[client])
    {
        // 死亡丢枪豁免：引擎 Event_Killed 先 DropWeapons（cs_player.cpp:1209）后设 m_lifeState，
        // 但 m_iHealth 在 TakeDamage 致死时已为 0——死亡丢枪必须真掉（武器+备弹掉落），不能拦
        if (GetClientHealth(client) <= 0)
        {
            BlockDrop[client] = false;
            return Plugin_Continue;    // 放行死亡丢枪
        }

        BlockDrop[client] = false;         // 刚装备武器后，都会阻挡一次丢武器的操作
        return Plugin_Handled;
    }

    if (SlotStatus[client][Primary] == weapon)
    {
        SlotStatus[client][Primary] = 0;
    }
    else if (SlotStatus[client][Secondary] == weapon)
    {
        SlotStatus[client][Secondary] = 0;
    }
    else if (SlotStatus[client][ExtraPrimary] == weapon)
    {
        SlotStatus[client][ExtraPrimary] = 0;
    }
    else if (SlotStatus[client][ExtraSecondary] == weapon)
    {
        SlotStatus[client][ExtraSecondary] = 0;
    }

    if (!SlotStatus[client][Primary] && SlotStatus[client][ExtraPrimary])    // 将扩展武器槽移到主要槽位
    {
        SlotStatus[client][Primary] = SlotStatus[client][ExtraPrimary];
        SlotStatus[client][ExtraPrimary] = 0;
    }

    if (!SlotStatus[client][Secondary] && SlotStatus[client][ExtraSecondary])
    {
        SlotStatus[client][Secondary] = SlotStatus[client][ExtraSecondary];
        SlotStatus[client][ExtraSecondary] = 0;
    }

    UpdateInventorySlots(client);

    return Plugin_Continue;
}
