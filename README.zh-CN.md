# CalcDayZ

[English](README.md)

CalcDayZ 将 **Mini DAYZ Original 1.4.1** 的生存玩法重写为原生 C11 程序，用同一套游戏核心、像素渲染器和操作界面适配四种彩屏计算器。桌面 SDL2 版本使用相同的核心与界面，供运行和验证。

<!-- demo-gallery -->
<table width="100%" align="center">
  <tr>
    <td width="33%" align="center"><strong>探索与战斗</strong></td>
    <td width="33%" align="center"><strong>库存与合成</strong></td>
    <td width="33%" align="center"><strong>竖屏操作</strong></td>
  </tr>
  <tr>
    <td width="33%" align="center" valign="top"><img src="docs/media/combat.gif" alt="探索与战斗" width="100%"></td>
    <td width="33%" align="center" valign="top"><img src="docs/media/craft.gif" alt="库存与合成" width="100%"></td>
    <td width="33%" align="center" valign="top"><img src="docs/media/portrait.gif" alt="竖屏操作" width="100%"></td>
  </tr>
</table>

使用实际共享 C 渲染器在桌面捕获，以预设演示场景展示游戏的 20 Hz 模拟流程。横屏为 320×240，竖屏为 320×528。[录制来源与复现方法](docs/media/README.md)。
<!-- /demo-gallery -->

| 平台 | SDK | 分辨率 | 程序格式 |
| --- | --- | --- | --- |
| TI-Nspire CX 系列 | Ndless | 320 × 240 | `.tns` |
| Casio fx-CG10 / fx-CG20 / fx-CG50 | fxSDK + gint | 384 × 216 | `.g3a` |
| TI-84 Plus CE 系列 | CE Toolchain | 320 × 240 | `.8xp` 与归档 AppVar |
| Casio ClassPad II | Hollyhock 2 | 320 × 528 | 启动 `.bin` 与原生代码文件 |

## 开始游戏

从海岸出发，探索村镇、森林、农场和军事地点，搜集食物、水、衣物和武器，处理失血、感染、骨折、潮湿与低温。制作工具、维护装备、搭建营地，并修复船只前往下一座岛屿。

物品目录保留199 个原版物品 ID（蘑菇已移除） 和 37 种远程武器，主武器、副武器、近战武器分别装备。界面提供角色与情景选择、背包和装备、制作、技能、地图、生存记录、帮助、暂停、保存和继续。打开背包、制作、技能或地图时，游戏时间继续推进；暂停和设置界面冻结游戏时间。

- [计算器安装、依赖和按键说明](docs/platforms.md)
- [构建及验证记录](docs/verification.md)
- [核心、地图、渲染和存档架构](docs/architecture.md)
- [原版参照及数据转换说明](docs/reference.md)

## 桌面运行

需要 C11 编译器、Make、Python 3、Pillow，以及 SDL2 开发头文件。准备 Original 1.4.1 的资源目录，其中应包含 `data.js`、`images/` 和本地化 XML 文件：

```sh
python3 -m pip install Pillow==13.0.0
make assets ORIGINAL_DIR=/path/to/original_docs
make desktop
./build/desktop/calcdayz
```

导入器会检查原版版本，并将素材转换为 `assets/calcdayz.cdza`。设备运行时直接使用原生程序和转换后的素材。

| 桌面按键 | 操作 |
| --- | --- |
| 方向键 / W A S D | 移动、选择 |
| 空格 | 开火；按当前界面提示执行操作 |
| E | 交互、物品操作菜单 |
| F | 近战攻击 |
| R / X | 换弹 / 切换武器或装备视图 |
| I 或 Tab / C / M / P | 背包 / 制作 / 地图 / 技能 |
| Enter / Esc | 确认 / 返回或暂停 |
| Q | 丢弃选中物品 |
| F5 / F9 | 保存 / 读取 |
| H 或 F1 | 生存指南 |

具体上下文操作以屏幕提示为准。ClassPad II 的竖屏界面还提供触摸控制。

## 编译与检查

```sh
python3 tools/catalog.py --check
make test
make desktop
make ce
make nspire
make cg
make classpad
```

各原生目标需要对应 SDK。[平台说明](docs/platforms.md)记录编译器版本、依赖安装、程序和资源文件位置。

桌面可复现运行示例：

```sh
./build/desktop/calcdayz --headless --screen play --ticks 1200 --script \
  --seed 42 --width 320 --height 240 --screenshot build/play.ppm
```

`--benchmark` 的输出属于当前主机；核心耐久检查的两小时指模拟时间。计算器运行速度与实际连续运行时间分别记录，不以主机结果替代。

## 原版参照与许可证

参照固定为 [`NextDev65/MiniDayZ`](https://github.com/NextDev65/MiniDayZ/tree/40ac9cf58af806e2d7c1c0638f6c3214042239b7/original_docs) 的 Original 1.4.1，提交 `40ac9cf58af806e2d7c1c0638f6c3214042239b7`。不使用 Plus 或 Reloaded 作为本版本的规则来源。

本仓库新编写的 C 源代码遵循 [GPL-3.0](LICENSE)。Mini DAYZ 名称与原版美术仍归各自权利人所有；原版 PNG、转换后的素材包与 Construct 运行时不嵌入本源码仓库。`docs/media/` 中的说明动图来自原生渲染器捕获，其中原版美术的所有权不变。详见[第三方说明](THIRD_PARTY_NOTICES.md)。
