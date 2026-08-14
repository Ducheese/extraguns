//========================================================================================
// 买弹：直接调用引擎 CCSPlayer::BuyGunAmmo（cs_player.cpp:3804-3834）
//
// BuyGunAmmo( CBaseCombatWeapon *pWeapon, bool bBlinkMoney ) 完整引擎语义：
//   CanPlayerBuy 检查 → 无弹种拒绝 → 满弹拒绝（池 >= MaxCarry）→
//   GiveAmmo( GetBuySize ) 加一夹（自动 clamp 上限）→ AddAccount( -GetCost ) 扣钱
//
// 上限/一夹/价格全部来自引擎本体（MaxCarry 内部读 convar，服务器改 ammo_xxx_max 自动跟随），
// 插件零硬编码。双持 = 对两把枪各调一次。
//========================================================================================

Handle g_hSDKCall_BuyGunAmmo = INVALID_HANDLE;

//========================================================================================
// SDKCall 准备
//========================================================================================

void PrepAmmoSDKCalls()
{
    Handle gc = LoadGameConfigFile(GAMEDATA);
    if (gc == INVALID_HANDLE)
        SetFailState("[Extra Guns] Failed to load gamedata for extraguns");

    StartPrepSDKCall(SDKCall_Player);
    PrepSDKCall_SetFromConf(gc, SDKConf_Signature, "BuyGunAmmo");
    PrepSDKCall_AddParameter(SDKType_CBaseEntity, SDKPass_ByValue);    // pWeapon（实体索引自动转指针）
    PrepSDKCall_AddParameter(SDKType_Bool, SDKPass_Plain);             // bBlinkMoney
    PrepSDKCall_SetReturnInfo(SDKType_PlainOldData, SDKPass_Plain);    // BuyResult_e
    g_hSDKCall_BuyGunAmmo = EndPrepSDKCall();
    if (g_hSDKCall_BuyGunAmmo == INVALID_HANDLE)
        SetFailState("[Extra Guns] Failed to prepare BuyGunAmmo SDKCall");

    delete gc;
}

void CloseAmmoSDKCalls()
{
    delete g_hSDKCall_BuyGunAmmo;
}

//========================================================================================
// 买弹调用
//========================================================================================

// 对单把枪调引擎 BuyGunAmmo；返回：0=买了（BUY_BOUGHT） 非 0=拒绝（1 满/无效 2 没钱 3 不可买）
int BuyGunAmmoReplica(int client, int weapon)
{
    return SDKCall(g_hSDKCall_BuyGunAmmo, client, weapon, 1);
}

// 对单把枪调引擎 BuyGunAmmo（带有效性校验）。
// 防跨回合死索引：回合重启 CleanUpMap 销毁武器实体不触发 WeaponDrop hook（s_PreserveEnts 不含
// weapon_），SlotStatus 残留的索引可能已失效或被复用——SDKType_CBaseEntity 会把死索引转成
// 无效指针进引擎 BuyGunAmmo 解引用崩溃，必须先验证实体有效、确实是武器且仍属于该玩家。
int BuyAmmoForWeapon(int client, int weapon)
{
    if (!IsValidPlayerWeapon(client, weapon))
        return 1;

    return BuyGunAmmoReplica(client, weapon);
}

// 槽买弹：两把枪各买一夹。同弹种时第二把会在引擎满弹判定处自然跳过（池共享）。
int BuyAmmoForSlot(int client, GunSlots slotA, GunSlots slotB)
{
    int result = 1;
    if (BuyAmmoForWeapon(client, SlotStatus[client][slotA]) == 0)
        result = 0;
    if (BuyAmmoForWeapon(client, SlotStatus[client][slotB]) == 0)
        result = 0;
    return result;
}

//========================================================================================
// 命令拦截
//========================================================================================

public Action Command_BuyAmmo1(int client, const char[] command, int args)    // 主武器槽买弹（仅一夹）
{
    if (!ExtraEnabled[client])    // per-player 未启用 → 原版
        return Plugin_Continue;

    if (!IsValidClient(client, true) || !IsClientInBuyZone(client))
        return Plugin_Continue;

    if (!(g_Enabled & 1))    // 主槽扩展未启用
        return Plugin_Continue;

    BuyAmmoForSlot(client, Primary, ExtraPrimary);     // 仅一夹，不用循环
    return Plugin_Handled;
}

public Action Command_BuyAmmo2(int client, const char[] command, int args)    // 副武器槽买弹（仅一夹）
{
    if (!ExtraEnabled[client])    // per-player 未启用 → 原版
        return Plugin_Continue;

    if (!IsValidClient(client, true) || !IsClientInBuyZone(client))
        return Plugin_Continue;

    if (!(g_Enabled & 2))    // 副槽扩展未启用
        return Plugin_Continue;

    BuyAmmoForSlot(client, Secondary, ExtraSecondary);     // 仅一夹，不用循环
    return Plugin_Handled;
}

// primammo/secammo（自动购买菜单）：引擎 AttemptToBuyAmmo 语义 = 循环买到满/钱尽
public Action CS_OnBuyCommand(int client, const char[] weapon)
{
    if (!ExtraEnabled[client])    // per-player 未启用 → 原版
        return Plugin_Continue;

    if (!IsValidClient(client, true) || !IsClientInBuyZone(client))
        return Plugin_Continue;

    CheckSlotStatus(client);    // 保证 SlotStatus 与实体一致再判断"恰好一把"

    if (StrEqual(weapon, "primammo", false) && (g_Enabled & 1))
    {
        while (BuyAmmoForSlot(client, Primary, ExtraPrimary) == 0) {}
        return Plugin_Handled;
    }
    else if (StrEqual(weapon, "secammo", false) && (g_Enabled & 2))
    {
        while (BuyAmmoForSlot(client, Secondary, ExtraSecondary) == 0) {}
        return Plugin_Handled;
    }

    // 买主/副武器：同槽恰好一把时设 BlockDrop，拦住引擎 DropRifle/DropPistol 的丢枪
    // → 旧枪留下变扩展槽、新枪进主槽（和捡武器强制双持一致）；0 把或双持时放行原版换枪
    if (weapon[0] != '\0')
    {
        char WeaponName[32];
        Format(WeaponName, sizeof(WeaponName), "weapon_%s", weapon);

        int WeaponSlot;
        if (GetTrieValue(GunSlotTrie, WeaponName, WeaponSlot))
        {
            // 已有同种武器 → 阻止购买，只补弹药（同槽两把各补一夹，循环补到满/钱尽）
            if (HasWeaponClass(client, WeaponName))
            {
                if (WeaponSlot == 1)
                {
                    while (BuyAmmoForSlot(client, Primary, ExtraPrimary) == 0) {}
                }
                else
                {
                    while (BuyAmmoForSlot(client, Secondary, ExtraSecondary) == 0) {}
                }

                return Plugin_Handled;
            }

            if (WeaponSlot == 1 && (g_Enabled & 1)
                && SlotStatus[client][Primary] && !SlotStatus[client][ExtraPrimary])
            {
                BlockDrop[client] = true;
            }
            else if (WeaponSlot == 2 && (g_Enabled & 2)
                && SlotStatus[client][Secondary] && !SlotStatus[client][ExtraSecondary])
            {
                BlockDrop[client] = true;
            }
            else
            {
                return Plugin_Continue;    // 无双持条件，引擎原版丢旧枪换新枪
            }

            CreateTimer(0.2, Timer_ResetBlockDrop, client);    // 防残留（买枪被拒时引擎不丢枪）
        }
    }

    return Plugin_Continue;
}
