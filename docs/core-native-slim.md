# Core-native-slim 实施记录

基线：85c1e493 (v1.1.4-rc1)。本分支先完成可证明的减法，不将未验证的 L4D2 源码布局或 SDK 槽位直接部署。

## 实施
- 取消注册动画拉伸、形变、专属准星识别；删除对应运行时适配层和原生形变 Hook 入口。
- 删除全局 cl_modelfastpath 写入和退出恢复所有权；保留现有 FPB 自身的原生门控及严格恢复。
- 将 Engine 绘制路径限制为 Tank 观测，Studio 路径限制为 Tank 观测与 FPB 最终绘制；不再识别任意拉伸目标、不再执行通用 pose modifier / pose copy。
- 保留已验证的 ABI、现有两个绘制 Hook、外部 FreeCamera ABI、回退和生命周期语义。默认配置去掉附属项，旧配置可读取；历史纯算法测试暂保留以便回归比较。

## 后续原生化证据门槛
1. 原生 view ID / CViewSetup：从目标源码确认主视图、阴影、反射、split-screen 的生成与生命周期；与实际 x86 DLL 指纹、签名及调用约定对照。先只读 shadow 验证，再替换推测逻辑。
2. FPB 原生局部门控：验证 ShouldDrawLocalPlayer/DrawModel 可见性与渲染列表、阴影路径、第三方 Hook 链的关系；现有一字节门控不提前删除。
3. Fast path：RC2 不再主动关闭全局快速路径；是否覆盖 FPB/模型 MOD 要实测。若存在遗漏，定位共同提交入口，不恢复全局无条件禁用。
4. Engine DrawModelExecute 观测仍服务 Tank，Studio 直达与普通路径覆盖不同；必须证明 Tank 锚点与 HUD 行为等价才能移除 Engine Hook。
5. FreeCamera 已有原生相机控制入口，先校验所有权、输入焦点、ABI 兼容，再决定是否改变 Hook。

验收：CI 回归与 x86 构建、Broker 双加载；实机同图同 MOD 同设置对比 RC1/RC2（平均帧时间、P99、阴影、第三人称、切图、退出、FPB 恢复、Tank/石头、DangoMusic）。禁止宣称未测的性能收益。

### 第二次提交
删除模块宿主的通用姿态修改和全局兼容需求接口；Tank 观测改用按帧绑定的直接回调，普通非 Tank 绘制在已验证目标索引处提前拒绝，保留不完整布局的原回退。新增核心模块组成静态回归检查。

### 第三次提交
- Studio 与可选 Engine 观测解耦：在共同 PE/SHA 指纹验证通过后，Engine 槽绑定失败不再撤销已安装的 Studio，Tank 保留 Studio 路线；未验证的 Engine 回调不会调用。
- FPB 直接绑定唯一最终绘制适配器；同一 draw 的相机姿态只计算一次，不复制已缓存 Rig，不重复读取同帧 Motion；关闭/无有效本机身份时提前退出预渲染检查。既有逐 draw 的视图隔离与恢复规则不变。
- 新原生入口/替代原生门控仍待真实源码和当前二进制证明，未添加未知 Hook。
