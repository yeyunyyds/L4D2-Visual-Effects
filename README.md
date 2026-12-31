## 1.1.5-rc1 实机候选

FPB 水平定位使用同帧校正。实时阴影隐藏默认关闭，仅影响第一人称本地身体。在第一人称身体 → 身体显示设置中可单独控制头部、手臂与阴影隐藏。模型位置菜单可分别清零或恢复最近保存的前后、左右、高度；没有自定义配置时恢复默认位置。

Present Broker V2 仅配合同代插件，支持单独使用。两个宿主先到先安装，固定转发入口在安装者退出后继续服务其他客户端。纯从端仅包含 vendor/present_broker/client.hpp，使用 l4npresent::Subscriber 和唯一 ID（3 起），在收到设备后接入，E_PENDING 时稍后重试。注销成功前必须保持回调有效。最多 32 个并发注册（含宿主）。

# L4D2 Visual Effects

面向《Left 4 Dead 2》的 **Windows x86 / L4N v2** 客户端视觉效果插件。插件及 DLL 名称均为 `L4D2Visual`。

**当前版本：v1.1.4。** [正式 Release](https://github.com/yeyunyyds/L4D2-Visual-Effects/releases/tag/v1.1.4) · [更新日志](docs/releases/v1.1.4.md) · [安装说明](docs/INSTALL.md) · [下载分支](https://github.com/yeyunyyds/L4D2-Visual-Effects/tree/zip)。

v1.1.4 基于已验收的 RC5，聚焦核心功能、原生相机、按需观测及运行时精简。上一正式版 [v1.1.3](https://github.com/yeyunyyds/L4D2-Visual-Effects/releases/tag/v1.1.3) 保留供回退。

上一正式版 v1.1.1： [下载正式安装包](https://github.com/yeyunyyds/L4D2-Visual-Effects/releases/tag/v1.1.1) · [安装说明](docs/INSTALL.md) · [更新日志](docs/releases/v1.1.1.md) · [对应源码](https://github.com/yeyunyyds/L4D2-Visual-Effects/tree/v1.1.1) · [下载分支](https://github.com/yeyunyyds/L4D2-Visual-Effects/tree/zip)。历史正式版 [v1.1.0](https://github.com/yeyunyyds/L4D2-Visual-Effects/releases/tag/v1.1.0)、[v1.0.0](https://github.com/yeyunyyds/L4D2-Visual-Effects/releases/tag/v1.0.0) 与 [v0.8.0](https://github.com/yeyunyyds/L4D2-Visual-Effects/releases/tag/v0.8.0) 保留供回退。

## 功能

> v1.1.4 核心精简：移除实体缩放、拉伸、附属动画及其准星选择菜单，不再干预 `cl_modelfastpath`。保留 FPB、FreeCamera、Tank、石头预测与原有外部 ABI。新增原生相机校验接管、实体目标筛选和 Tank 按需观测；FPB 仍采用原有四档兼容及回退逻辑。

| 菜单入口 | 功能 | 默认 |
| --- | --- | --- |
| 第一人称身体（FPB） | 原生角色身体显示、头/手臂骨骼隐藏、动态锚点、逐模型校准和可选第三人称兼容 | 关闭 |
| FreeCamera | WASD/鼠标自由飞行、Space 上升、Shift 下降、速度设置、第一人称武器隐藏 | 关闭，F6 绑定默认关闭 |
| Tank 行为预测 | 朝向、攻击范围、动作计时、红色 HUD 范围提醒、建筑遮挡修复 | 关闭 |
| Tank 石头预测 | 轨迹与静态世界落点、绘制样式配置 | 关闭 |
| 菜单与诊断 | F10 菜单、外观、Info/Debug 日志与各模块状态 | Info 日志 |

**FPB** 使用经过验证的原生 `C_TerrorPlayer::DrawModel` 路径，启用时只修改本地人物绘制门控中的一字节跳转位移，关闭时检查原始字节恢复；异常时报告 `Unknown`，不会盲目覆盖第三方修改。已移除纯诊断型 `ShouldDraw` Hook。FPB 关闭时不会再额外读取 Studio 模型数据。第三人称兼容提供关闭 / 猜测（Guess）/ 复合（Hybrid）/ 原生（Native）四档，默认关闭。Native 优先验证原生信号，必要时降级到 Hybrid；原生查询不可用时，合法 RawInput 正值仅用于否决 FPB。Guess/Hybrid 不执行 Native 专属查询。保留原生门控恢复保护及可选自动恢复，不能保证识别所有 MOD 或服务器中的本机模型。FreeCamera 保留人物世界原位。

> **FreeCamera 外部控制（ABI v4）**。外部请求先等待首次 AFK 阈值（默认10秒），期间保持原生视角；手动和外部共用启停开关，键鼠优先，外部调用方可选择接管后返回第一人称，闲置 1–30 秒（默认 3 秒）后交还外部；支持 GetPose，F6/配置快捷键或菜单关闭当前视角并重新等待首次闲置时间。见 [外部 Camera API 说明](docs/FREE-CAMERA-EXTERNAL-ABI.md)。

**FreeCamera** 可通过菜单直接切换；F6 绑定需要在菜单中单独开启，默认不占用 F6。三个 ClientMode Hook 在第一次实际请求 FreeCamera 时才安装，以后关闭时透传原生调用。第一人称武器隐藏与人物世界位置保持相互独立。菜单中的「运行数据与诊断」用于查看 Hook、运行阶段与计数。服务器环境下的鼠标转向卡顿曾有反馈，本版包含额外鼠标采样修复，但尚未取得修复后的服务器实机复验结论。

FreeCamera 新增文字输入兼容（默认开），经过验证的文字焦点阻止移动及外部运镜误接管。匹配支持 Broker V1 的 DangoMusic 时，两个插件共享 Present 事务；不要求用户使用特定版本的 L4N。

本版支持 `freeCamera.hotkey` 字符串配置，可在 `hud.json` 中手动改为 `f7`、`p` 等；现有 `f6Binding` 继续控制是否启用快捷键，默认 F6、默认关闭。详见 [FreeCamera 配置说明](docs/FREE-CAMERA.md)。

**Tank 遮挡修复** 使用只读的世界几何 `TraceRay` 判断。建筑遮住 Tank 时，预测 HUD 的计时条、方向箭头、范围线和红色填充同步隐藏；目标连线沿用原行为。三点射线是近似判断，不是逐像素深度测试，动态物体及半遮挡结果可能不同。**本版本不修改任何 Tank 或特感的原生 Glow 属性，也不包含特感独立描边功能。** 旧配置 `tankPrediction.warnOutline` 被忽略，不再保存。

石头落点使用静态世界碰撞估算：固定重力 320，假定碰撞箱半尺寸 16；不代表实际命中区域，不保证动态实体碰撞或网络时序。FPB、Tank 观测及 HUD 仍复用已验证的 Source / Studio / D3D9 接口。

## 安装与更新

参见 [安装说明](docs/INSTALL.md)。从正式 Release 下载 `L4D2Visual-1.1.4.zip`，解压后得到 `bin/` 和 `README.md`，将 `bin/` 合并到游戏目录。**更新前完全退出游戏，备份 `L4D2Visual.dll` 和 `bin/neko/plugins/L4D2Visual/hud.json`**；不要替换游戏自带的 `studiorender.dll`。可保留旧配置；旧版形变、附属动画、Glow 和喷漆键不再生效。

只支持明确校验过的 Windows x86 游戏模块；指纹不匹配时相关原生功能会拒绝执行。对于第三方插件、特殊模型、不同 DXVK/D3D9 环境，不承诺全面兼容。客户端 HUD 的射线/计时预测也不代表服务器的真实判定。**不对联机或 VAC 安全作保证**，请先在离线环境验收。

## 构建及发布状态

`v1.1.4` 使用 GitHub Actions 从正式版本源码构建、验证并发布 Windows x86 安装包、配套源码 ZIP 和 SHA-256 校验文件；`main` 仍保留日常候选 CI。版本标签与安装包源码对应，历史 Release 不会覆盖。

```sh
ASAN_OPTIONS=detect_leaks=0 bash scripts/test.sh
CXX_X86=i686-w64-mingw32-g++-posix bash scripts/build-mingw.sh
python3 scripts/package.py
```

构建产物为 `build/L4D2Visual-1.1.4.zip`。源码、依赖许可与署名见 [LICENSE](LICENSE)、[NOTICE.md](NOTICE.md) 和 [v1.1.4 更新日志](docs/releases/v1.1.4.md)。安装包内的 README 附有完整许可内容。

## 设计与说明

- [FreeCamera 与第一人称武器隐藏](docs/FREE-CAMERA.md)
- [第一人称身体和骨骼处理](docs/FIRST-PERSON-BODY-ANATOMY.md)
- [Tank 范围提醒与建筑遮挡](docs/TANK-WARNINGS.md)
- [模块组成和运行时生命周期](docs/MODULE-ARCHITECTURE.md)
- [石头预测](docs/design/tank-rock-prediction.md)
- [日志说明](docs/LOGGING.md)

本项目基于 GPL-3.0 发布，不捆绑游戏 DLL、游戏模型或其他插件二进制。
