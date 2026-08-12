//========================================================================================
// 弹药购买：扩展武器也买满备弹（两把同弹种 → 双倍上限）
//========================================================================================

public Action Command_BuyAmmo1(int client, const char[] command, int args)
{
    if (!client) client = 1;

    if (!IsClientInBuyZone(client))
        return Plugin_Continue;

    if (GetConVarInt(cvarIsEnabled) == 0 || GetConVarInt(cvarIsEnabled) == 2)
        return Plugin_Continue;

    ExtraBuyAmmo1(client);

    return Plugin_Handled;
}

public Action Command_BuyAmmo2(int client, const char[] command, int args)
{
    if (!client) client = 1;

    if (!IsClientInBuyZone(client))
        return Plugin_Continue;

    if (GetConVarInt(cvarIsEnabled) == 0 || GetConVarInt(cvarIsEnabled) == 1)
        return Plugin_Continue;

    ExtraBuyAmmo2(client);

    return Plugin_Handled;
}

public Action CS_OnBuyCommand(int client, const char[] weapon)
{
    if (!client) client = 1;

    if (!IsClientInBuyZone(client))
        return Plugin_Continue;

    if (StrEqual(weapon, "primammo", false) && (GetConVarInt(cvarIsEnabled) == 1 || GetConVarInt(cvarIsEnabled) == 3))
    {
        ExtraBuyAmmo1(client);
        return Plugin_Handled;
    }
    else if (StrEqual(weapon, "secammo", false) && (GetConVarInt(cvarIsEnabled) == 2 || GetConVarInt(cvarIsEnabled) == 3))
    {
        ExtraBuyAmmo2(client);
        return Plugin_Handled;
    }

    return Plugin_Continue;
}

void ExtraBuyAmmo1(int client)
{
    int ammotype1 = -1;
    int ammotype2 = -1;
    int multiplier = 1;

    if (SlotStatus[client][Primary])
        ammotype1 = GetEntProp(SlotStatus[client][Primary], Prop_Data, "m_iPrimaryAmmoType");         // 漏了购买区识别
    if (SlotStatus[client][ExtraPrimary])
        ammotype2 = GetEntProp(SlotStatus[client][ExtraPrimary], Prop_Data, "m_iPrimaryAmmoType");
    if (ammotype1 == ammotype2 && ammotype1 != -1 && ammotype2 != -1)
        multiplier = 2;

    if (multiplier == 1)
    {
        if (ammotype1 != -1 && ammotype1 <= 10)
            SetEntProp(client, Prop_Data, "m_iAmmo", GetAmmoMax(ammotype1), 4, ammotype1);
        if (ammotype2 != -1 && ammotype2 <= 10)
            SetEntProp(client, Prop_Data, "m_iAmmo", GetAmmoMax(ammotype2), 4, ammotype2);
    }
    else if (multiplier == 2)    // 如果两把武器都是同样的弹药，那总共就会加双倍
    {
        SetEntProp(client, Prop_Data, "m_iAmmo", GetAmmoMax(ammotype1)*2, 4, ammotype1);
    }
}

void ExtraBuyAmmo2(int client)
{
    int ammotype1 = -1;
    int ammotype2 = -1;
    int multiplier = 1;

    if (SlotStatus[client][Secondary])
        ammotype1 = GetEntProp(SlotStatus[client][Secondary], Prop_Data, "m_iPrimaryAmmoType");         // 漏了购买区识别
    if (SlotStatus[client][ExtraSecondary])
        ammotype2 = GetEntProp(SlotStatus[client][ExtraSecondary], Prop_Data, "m_iPrimaryAmmoType");
    if (ammotype1 == ammotype2 && ammotype1 != -1 && ammotype2 != -1)
        multiplier = 2;

    if (multiplier == 1)
    {
        if (ammotype1 != -1 && ammotype1 <= 10)
            SetEntProp(client, Prop_Data, "m_iAmmo", GetAmmoMax(ammotype1), 4, ammotype1);
        if (ammotype2 != -1 && ammotype2 <= 10)
            SetEntProp(client, Prop_Data, "m_iAmmo", GetAmmoMax(ammotype2), 4, ammotype2);
    }
    else if (multiplier == 2)    // 如果两把武器都是同样的弹药，那总共就会加双倍
    {
        SetEntProp(client, Prop_Data, "m_iAmmo", GetAmmoMax(ammotype1)*2, 4, ammotype1);
    }
}

stock int GetAmmoMax(int ammotype)
{
    if (ammotype == ammo_50AE)
        return ammo_50AE_max;
    else if (ammotype == ammo_762mm)
        return ammo_762mm_max;
    else if (ammotype == ammo_556mm)
        return ammo_556mm_max;
    else if (ammotype == ammo_556mm_box)
        return ammo_556mm_box_max;
    else if (ammotype == ammo_338mag)
        return ammo_338mag_max;
    else if (ammotype == ammo_9mm)
        return ammo_9mm_max;
    else if (ammotype == ammo_buckshot)
        return ammo_buckshot_max;
    else if (ammotype == ammo_45acp)
        return ammo_45acp_max;
    else if (ammotype == ammo_357sig)
        return ammo_357sig_max;
    else if (ammotype == ammo_57mm)
        return ammo_57mm_max;

    return -1;
}
