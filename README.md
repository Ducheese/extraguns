# Extra Guns（双主武器/双副武器系统）

允许玩家同时携带两把主武器、两把副武器的 SourceMod 插件，基于 [AlliedModders 原版插件](https://forums.alliedmods.net/showthread.php?t=134345) 重写，针对 CS:S 引擎做了备弹转移修复与功能扩展。

## 功能

- **双主 / 双副武器**：`sm_extraguns_enable` 控制扩展槽位（1=扩展主武器、2=扩展副武器、3=两者）
- **per-player 开关**：`sm_extraguns` 按玩家切换全部功能（默认关闭）
- **双击切换**：连按两次 `slot1` / `slot2` 切换两把主 / 副武器（间隔 `sm_extraguns_interval`，默认 0.3 秒）
- **滚轮四枪循环**：拦截 `invnext` / `invprev`，按主 → 主扩展 → 副 → 副扩展循环（空槽跳过）。CS:S 所有武器 `iPosition` 均为 1，原版滚轮滚不到同槽第二把，必须服务器端接管
- **买枪强制双持**：同槽只有一把时买新枪，拦截引擎自动丢枪，旧枪升级为扩展槽
- **买弹**：`buyammo1` / `buyammo2` / `primammo` / `secammo` 直接调用引擎 `BuyGunAmmo`，上限读服务器 `ammo_xxx_max` convar，插件零硬编码
- **备弹"跟枪走"修复**：原版引擎换枪时会把玩家全部备弹塞进旧枪隐藏属性再清零（弹种唯一性检查永远判定"无同弹种"，导致双持后备弹全丢）。本插件用 DHook 拦截 `CCSPlayer::Weapon_Equip`：Pre 快照备弹池，Post 恢复备弹池 + 清零旧枪隐藏备弹；手动丢枪不受影响，队友捡枪仍有弹

## 目录结构

```
addons\sourcemod\
├── gamedata\extraguns.gamedata.txt   DHook 签名与偏移（Weapon_Equip / BuyGunAmmo）
├── plugins\extraguns.smx             编译产物
└── scripting\
    ├── extraguns.sp                  入口（注册命令 / 事件 / 监听器）
    └── ExtraGuns\                    分模块实现
        ├── global.inc                全局定义与变量（槽位记账 / per-player 开关）
        ├── gunslottrie.inc           武器名单（内置 + configs/NewWeaponsInfo.txt 扩展）
        ├── helper.inc                工具函数（槽位重建 / 列表记账）
        ├── listener.inc              玩家交互（双击切换 / 滚轮循环 / sm_extraguns 开关）
        ├── sdkhooks.inc              SDKHooks 跟踪（装备 / 拾取 / 丢弃，强制双持）
        ├── buyammo.inc               买弹（BuyGunAmmo SDKCall 引擎语义）
        └── detours.inc               DHook 备弹修复
```

## 可调参数

| ConVar | 默认值 | 说明 |
| :--- | :--- | :--- |
| sm_extraguns | "0" | per-player 总开关（无参数切换；`sm_extraguns 1` / `0` 显式设置） |
| sm_extraguns_enable | "3" | 0 禁用；1 扩展主武器；2 扩展副武器；3 两者 |
| sm_extraguns_interval | "0.3" | 双击判定间隔（秒） |
