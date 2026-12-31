# 全身可动钢铁侠机器人（10 路 SG90S × 随身智能行宠开发板）

基于 **ESP32 随身智能行宠主控板 V0.1**（源自 [`cdh66666/smart-pet-wifi-controller`](https://github.com/cdh66666/smart-pet-wifi-controller)）与 **10 颗 SG90S 舵机** 打造的 22cm 桌面级全身可动钢铁侠（Mark 85 风格）。

无需外接舵机扩展板，直接吃满板载 10 路原生 PWM；支持手机热点直连“贾维斯 HUD”网页遥控、4DOF 双足平滑步态、10 套招牌动作、电动面罩开合、以及 5 颗 WS2812B 反应堆/双眼/掌心炮联动灯效。

---

## 概念效果图

| 正面定妆（22cm 桌面机甲比例） | 背部开盖（行宠开发板 + 2S 电池 + SG90S） |
| :---: | :---: |
| ![正面定妆](concepts/ironman_hero_concept.jpg) | ![背部电子仓](concepts/ironman_rear_electronics.jpg) |

---

## 仓库结构

```text
ironman-sg90s-robot/
├── README.md                              # 项目总览与 AI Agent 交接指南
├── DESIGN_PLAN.md                         # 22cm 整机尺寸、10 路引脚映射、公差规范与完整 BOM
├── concepts/
│   ├── ironman_hero_concept.jpg           # 正面定妆概念图
│   └── ironman_rear_electronics.jpg       # 背部电子仓开盖与 SG90S 布局图
└── firmware/
    └── ironman_wifi/
        ├── ironman_wifi.ino               # ESP32 主固件（零外部库依赖，arduino-cli 已编译通过）
        └── web_ui.h                       # 手机端红金科幻风格控制台（遥控/动作/灯光/10路校准）
```

---

## 硬件规格与关键约束（重要）

复用 **随身智能行宠主控板 V0.1**（`ESP32-WROOM-32D-N16`）：
- **10 路原生舵机口**：`H1` (`SERVO1~8`) + `H2` (`SERVO9~10`)，对应 GPIO：`32, 33, 25, 26, 27, 14, 12, 13, 22, 23`
- **供电边界**：2S 锂电输入（带 IP2325 Type-C 充电）+ **XL4005 5V/3A 降压**。
  - **注意**：10 颗 SG90S 同时堵转会超过 3A 导致掉压重启，因此固件已做**错峰上电归中**与**五次平滑插值**；结构设计须严控整机重量 **< 380 g**，并将 WS2812B 亮度限制在 45% 以内。
- **灯效接口（`CN2`）**：`GPIO4 (TX1)` + 5V + GND，串接 5 颗 WS2812B（0:胸口反应堆、1:左眼、2:右眼、3:左掌心炮、4:右掌心炮）。
- **视觉/扩展预留**：`CN3` (`IO16/17`, UART2) 预留接 MaixCAM 做人脸锁定掌心炮瞄准；`CN4` (`IO19/18`, I2C) 预留接 MPU6050 或 PCA9685。
- **NVS 隔离**：固件使用独立命名空间 `"ironman"`，不会覆盖原行宠 `"smartpet"` 的舵机校准数据。

详细尺寸、关节限位、3D 打印公差与 BOM 见 [DESIGN_PLAN.md](DESIGN_PLAN.md)。

---

## 编译与烧录

依赖环境：`arduino-cli` + `esp32:esp32`（已在 `3.3.11` 验证 0 报错通过，无需安装任何第三方库）。

```powershell
# 编译
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/ironman_wifi

# 查看串口并烧录（注意确认行宠开发板对应的 CH340 端口）
arduino-cli board list
arduino-cli upload -p COMx --fqbn esp32:esp32:esp32 firmware/ironman_wifi
```

上电后手机连接无密码热点 **`IronMan-XXXXXX`**，访问 `http://192.168.4.1` 即可使用。

---

## 给后续 AI Agent / 开发者的交接清单（Roadmap）

目前**已完成**：
- [x] 开发板硬件能力核对与 10 路 SG90S 自由度分配
- [x] 外观定妆图 & 背部电子仓开盖概念图
- [x] 整机尺寸规划、打印公差与 BOM（`DESIGN_PLAN.md`）
- [x] ESP32 固件与手机端“贾维斯 HUD”控制台（已通过 `arduino-cli` 编译验证）

**待继续推进（推荐下一步任务）**：
- [ ] **机械骨架与 3D 打印模型（CAD / STEP / STL）**：按 `DESIGN_PLAN.md` 的 220mm 分段尺寸和 SG90S 公差，建立可打印的内骨架（双端支撑髋/踝/肩关节、背部主控板与 2S 电池仓、头盔电动面罩连杆）及分色装甲外壳。
- [ ] **MaixCAM 视觉联动**：复用 `cdh66666/smart-pet-wifi-controller` 的 `CN3 (IO16/17)` UART2 协议，在 `ironman_wifi.ino` 中增加“人脸追踪 → 自动转头 + 抬右手掌心炮瞄准发光”模式。
- [ ] **步态与动作实机微调**：打印装配后，根据实机重心微调 4DOF 步态相位幅度（`tilt` / `stride`）及 10 套招牌动作关键帧。
- [ ] **可选升级分支**：如需增加真膝关节（14~16 DOF），可通过 `CN4 (I2C)` 挂载 PCA9685 并在 2S 电池端并接一路 5V/5A UBEC 专供下肢舵机。
