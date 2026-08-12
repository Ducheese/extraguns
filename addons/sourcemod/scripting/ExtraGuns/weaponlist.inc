//========================================================================================
// 武器名单：trie（weapon_xxx → 1主/2副）+ configs/NewWeaponsInfo.txt 扩展
//========================================================================================

void SetGunSlotTrie()
{
    GunSlotTrie = CreateTrie();

    SetTrieValue(GunSlotTrie, "weapon_galil", 1);
    SetTrieValue(GunSlotTrie, "weapon_ak47", 1);
    SetTrieValue(GunSlotTrie, "weapon_scout", 1);
    SetTrieValue(GunSlotTrie, "weapon_sg552", 1);
    SetTrieValue(GunSlotTrie, "weapon_awp", 1);
    SetTrieValue(GunSlotTrie, "weapon_g3sg1", 1);
    SetTrieValue(GunSlotTrie, "weapon_famas", 1);
    SetTrieValue(GunSlotTrie, "weapon_m4a1", 1);
    SetTrieValue(GunSlotTrie, "weapon_aug", 1);
    SetTrieValue(GunSlotTrie, "weapon_sg550", 1);
    SetTrieValue(GunSlotTrie, "weapon_m3", 1);
    SetTrieValue(GunSlotTrie, "weapon_xm1014", 1);
    SetTrieValue(GunSlotTrie, "weapon_mac10", 1);
    SetTrieValue(GunSlotTrie, "weapon_tmp", 1);
    SetTrieValue(GunSlotTrie, "weapon_mp5navy", 1);
    SetTrieValue(GunSlotTrie, "weapon_ump45", 1);
    SetTrieValue(GunSlotTrie, "weapon_p90", 1);
    SetTrieValue(GunSlotTrie, "weapon_m249", 1);

    SetTrieValue(GunSlotTrie, "weapon_glock", 2);
    SetTrieValue(GunSlotTrie, "weapon_usp", 2);
    SetTrieValue(GunSlotTrie, "weapon_p228", 2);
    SetTrieValue(GunSlotTrie, "weapon_deagle", 2);
    SetTrieValue(GunSlotTrie, "weapon_elite", 2);
    SetTrieValue(GunSlotTrie, "weapon_fiveseven", 2);

    char filepath[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, filepath, PLATFORM_MAX_PATH, "configs/NewWeaponsInfo.txt");
    Handle file = OpenFile(filepath, "r");

    if (file != INVALID_HANDLE)
    {
        char fileline[256];
        char data[8][256];

        WeaponsCount = 0;

        while (ReadFileLine(file, fileline, 256))
        {
            if (ExplodeString(fileline, "><", data, 8, 256) == 8)             // 把fileline按><分部分放进data里
            {
                if (strlen(data[0]) > 0 && strlen(data[1]) > 0)
                {
                    TrimString(data[1]);
                    if (StrEqual("hegrenade", data[1], false)
                    || StrEqual("smokegrenade", data[1], false)
                    || StrEqual("flashbang", data[1], false)
                    || StrEqual("knife", data[1], false)
                    || StrEqual("c4", data[1], false))
                        continue;

                    WeaponsCount++;

                    TrimString(data[0]);
                    if (strlen(data[0]) > 0)
                        ReplaceString(data[0], strlen(data[0]), "<", "");      // 去掉最开头的<

                    char PreStr[] = "weapon_";
                    char Str[32];
                    Format(Str, sizeof(Str), "%s%s", PreStr, data[0]);

                    if (StrEqual("galil", data[1], false)
                    || StrEqual("ak47", data[1], false)
                    || StrEqual("scout", data[1], false)
                    || StrEqual("sg552", data[1], false)
                    || StrEqual("awp", data[1], false)
                    || StrEqual("g3sg1", data[1], false)
                    || StrEqual("famas", data[1], false)
                    || StrEqual("m4a1", data[1], false)
                    || StrEqual("aug", data[1], false)
                    || StrEqual("sg550", data[1], false)
                    || StrEqual("m3", data[1], false)
                    || StrEqual("xm1014", data[1], false)
                    || StrEqual("mac10", data[1], false)
                    || StrEqual("tmp", data[1], false)
                    || StrEqual("mp5navy", data[1], false)
                    || StrEqual("ump45", data[1], false)
                    || StrEqual("p90", data[1], false)
                    || StrEqual("m249", data[1], false))
                    {
                        SetTrieValue(GunSlotTrie, Str, 1);
                    }

                    if (StrEqual("glock", data[1], false)
                    || StrEqual("usp", data[1], false)
                    || StrEqual("p228", data[1], false)
                    || StrEqual("deagle", data[1], false)
                    || StrEqual("elite", data[1], false)
                    || StrEqual("fiveseven", data[1], false))
                    {
                        SetTrieValue(GunSlotTrie, Str, 2);
                    }
                }
            }
        }
    }
}

void CloseGunSlotTrie()
{
    CloseHandle(GunSlotTrie);
}
