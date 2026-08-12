# Extra Guns（双主武器/双副武器系统）

允许玩家同时携带两把主武器、两把副武器的 SourceMod 插件，基于 [AlliedModders 原版插件](https://forums.alliedmods.net/showthread.php?t=134345) 重写。

## 功能

- **双主武器 / 双副武器**：`sm_extraguns_enable` 控制扩展槽位（1=扩展主武器、2=扩展副武器、3=两者都要）
- **双击切换**：连按两次 `slot1` / `slot2` 切换两把主 / 副武器（间隔由 `sm_extraguns_interval` 控制，默认 0.3 秒）
- **扩展武器弹药购买**：`buyammo1` / `buyammo2` 会把两把同弹种武器的备弹都买满（双倍上限）
- **★ 备弹"跟枪走"修复**：原版引擎在装备新枪时会自动丢弃同槽旧枪，并把玩家全部备弹塞进旧枪的隐藏属性 `m_iExtraPrimaryAmmo` 后清零玩家备弹池（弹种唯一性检查发生在新枪加入列表之前，永远判定"无同弹种"）——捡起第二把枪后两把枪的备弹全部丢失。本插件用 DHook 拦截 `CCSPlayer::Weapon_Equip`：
  - Pre 阶段快照玩家备弹池与旧枪弹种
  - Post 阶段恢复玩家备弹池 + 清零旧枪实体的隐藏备弹
  - 手动丢枪路径（`CSWeaponDrop` 直接调用）不受影响，队友拾取掉落的枪仍能获得备弹

## 目录结构

```
addons\sourcemod\
├── gamedata\extraguns.gamedata.txt   DHook 签名与偏移（Weapon_Equip / m_iExtraPrimaryAmmo）
├── plugins\extraguns.smx             编译产物
└── scripting\
    ├── extraguns.sp                  入口
    └── ExtraGuns\                    分模块实现
        ├── global.inc                全局定义与变量
        ├── weaponlist.inc            武器名单（内置 + configs/NewWeaponsInfo.txt 扩展）
        ├── ammo.inc                  弹药购买
        ├── slots.inc                 槽位与双击切换
        ├── sdkhooks.inc              SDKHooks 跟踪（装备/拾取/丢弃）
        └── detours.inc               DHook 备弹修复
```

## 依赖与编译

- 依赖 **DHooks 扩展**（`dhooks.inc`），以及 `sdkhooks` / `cstrike` 官方扩展
- 编译需要 **SourceMod 1.13+ 的 spcomp64**（1.13 之前的编译器不识别新版 include 的 `typedef Address = int64;` 语法；1.13 命令回调参数类型为 `int`，代码已按此编写，1.11/1.12 亦兼容）
- 涉及逆向签名的插件必须用对应架构的编译器：`windows` 键 → 32 位 spcomp，`windows64` 键 → 64 位 spcomp64，混用进图会闪退

## 可调参数

| ConVar | 默认值 | 说明 |
| :--- | :--- | :--- |
| sm_extraguns_enable | "3" | 0 禁用；1 扩展主武器；2 扩展副武器；3 两者都扩展 |
| sm_extraguns_interval | "0.3" | 双击判定间隔（秒） |

## 自定义武器（configs/NewWeaponsInfo.txt）

把自定义武器加入扩展名单，每行一个，`><` 分隔武器 classname 与槽位（1=主武器，2=副武器），`;` 开头为注释：

```
weapon_xxx><1
```

## 借物表（Credits）

- 原版插件 - Blodia & Ducheese (https://forums.alliedmods.net/showthread.php?t=134345)
- 备弹丢失根因分析 - 依据 [source-engine-czero](https://github.com/dangeroustech/source-engine-czero) 源码 `cs_player.cpp`（`Weapon_Equip` / `CSWeaponDrop`）逆向对照
