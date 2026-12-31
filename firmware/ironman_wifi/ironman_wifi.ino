#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <esp_arduino_version.h>
#include <math.h>
#include "web_ui.h"

// ============================================================================
// 钢铁侠 10 路 SG90S 固件 v1.0
// 适配硬件：随身智能行宠主控板 V0.1 (ESP32-WROOM-32D-N16)
//   - H1/H2 10 路舵机 PWM：GPIO 32,33,25,26,27,14,12,13,22,23
//   - CN2-1 (GPIO4)：WS2812B 5 颗串联灯效（反应堆 + 双眼 + 左右掌心炮）
//   - 电池 ADC：GPIO35（2S 锂电，分压比 15.1 / 5.1）
//   - 状态灯：GPIO2
// NVS 独立命名空间 "ironman"，与原行宠 "smartpet" 参数互不冲突。
// ============================================================================

namespace Config {
constexpr char AP_NAME_PREFIX[] = "IronMan-";
constexpr uint8_t DNS_PORT = 53;
constexpr uint16_t HTTP_PORT = 80;

constexpr uint8_t SERVO_COUNT = 10;
// 物理引脚顺序与随身智能行宠主控板 V0.1 完全一致
constexpr uint8_t SERVO_PINS[SERVO_COUNT] = {32, 33, 25, 26, 27, 14, 12, 13, 22, 23};

// 逻辑关节索引定义
enum Joint : uint8_t {
  L_HIP = 0,
  R_HIP = 1,
  L_ANKLE = 2,
  R_ANKLE = 3,
  L_SHOULDER = 4,
  R_SHOULDER = 5,
  L_ARM_OUT = 6,
  R_ARM_OUT = 7,
  HEAD_YAW = 8,
  FACEPLATE = 9
};

constexpr int8_t DEFAULT_OFFSETS[SERVO_COUNT] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
constexpr int8_t DEFAULT_MIN_ANGLES[SERVO_COUNT] = {-40, -40, -32, -32, -70, -70, -15, -15, -55, 0};
constexpr int8_t DEFAULT_MAX_ANGLES[SERVO_COUNT] = { 40,  40,  32,  32,  70,  70,  70,  70,  55, 65};
constexpr uint8_t DEFAULT_CHANNEL_MAP[SERVO_COUNT] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
// 左右对称安装的关节默认右半身镜像，可在网页校准页随时修改并掉电保存
constexpr uint8_t DEFAULT_REVERSE[SERVO_COUNT] = {0, 1, 0, 1, 0, 1, 0, 1, 0, 0};

constexpr uint16_t SERVO_FREQ = 50;
constexpr uint8_t SERVO_RESOLUTION = 16;
constexpr uint16_t SERVO_MIN_US = 500;
constexpr uint16_t SERVO_MAX_US = 2500;
constexpr uint16_t SERVO_PULSE_STEP_US = 5;
constexpr int MOTION_LIMIT_DEG = 75;

// WS2812B 5 颗灯珠串联，接 CN2-1 (TX1 / GPIO4)
constexpr uint8_t LED_PIN = 4;
constexpr uint8_t LED_COUNT = 5; // 0:方舟反应堆 1:左眼 2:右眼 3:左掌心炮 4:右掌心炮

constexpr uint8_t STATUS_LED = 2;
constexpr uint8_t BATTERY_ADC = 35;
constexpr float BATTERY_DIVIDER = 15.1f / 5.1f;

constexpr uint32_t CONTROL_TICK_MS = 20;
constexpr uint32_t PHONE_WATCHDOG_MS = 650;
constexpr float GAIT_PERIOD_MIN = 0.50f;
constexpr float GAIT_PERIOD_MAX = 1.40f;
}  // namespace Config

WebServer server(Config::HTTP_PORT);
DNSServer dnsServer;
Preferences preferences;

enum MoveDirection : int8_t { MOVE_BACKWARD = -1, MOVE_STOP = 0, MOVE_FORWARD = 1, MOVE_RIGHT = 2, MOVE_LEFT = 3 };
enum LedMode : uint8_t { LED_IDLE = 0, LED_REPULSOR_R = 1, LED_REPULSOR_BOTH = 2, LED_FLIGHT = 3, LED_OFF = 4 };

struct RobotState {
  MoveDirection requestedMove = MOVE_STOP;
  MoveDirection activeMove = MOVE_STOP;
  float gaitPeriod = 0.85f;
  uint16_t actionTempo = 100;
  int headYaw = 0;
  int faceplate = 0;
  bool calibrating = false;
  LedMode ledMode = LED_IDLE;
  LedMode poseLedOverride = LED_IDLE;
  bool usePoseLed = false;
  uint32_t lastPhoneCmdMs = 0;
} robot;

int8_t servoOffsets[Config::SERVO_COUNT];
int8_t jointMinAngles[Config::SERVO_COUNT];
int8_t jointMaxAngles[Config::SERVO_COUNT];
uint8_t channelMap[Config::SERVO_COUNT];
uint8_t servoReverse[Config::SERVO_COUNT];

float targetAngles[Config::SERVO_COUNT] = {0};
float outputAngles[Config::SERVO_COUNT] = {0};
float calPreviewAngles[Config::SERVO_COUNT] = {0};
uint16_t lastPulseUs[Config::SERVO_COUNT] = {0};

float gaitPhase = 0.0f;
float moveStartAngles[Config::SERVO_COUNT] = {0};
uint32_t moveTransStartMs = 0;
bool stoppingMotion = false;

uint8_t activePose = 0;
uint8_t activePoseFrame = 0;
uint32_t poseFrameStartMs = 0;
float poseFrameStart[Config::SERVO_COUNT] = {0};

int8_t pwmTestChannel = -1;
uint32_t pwmTestStartMs = 0;
uint32_t lastControlTickMs = 0;
uint32_t lastLedTickMs = 0;
String apName;

// ============================================================================
// 零依赖 WS2812B 驱动（基于 ESP32 3.x 原生 RMT）
// ============================================================================
static bool rmtLedReady = false;
static uint8_t ledRgb[Config::LED_COUNT][3] = {{0}};

void initWs2812() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  // 10MHz RMT tick -> 1 tick = 100ns
  rmtLedReady = rmtInit(Config::LED_PIN, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 10000000);
#else
  rmtLedReady = false;
#endif
}

void setPixel(uint8_t idx, uint8_t r, uint8_t g, uint8_t b) {
  if (idx >= Config::LED_COUNT) return;
  // 限流保护：最大亮度压至约 45%，避免抢占 5V/3A 舵机供电
  ledRgb[idx][0] = (uint8_t)((r * 115) >> 8);
  ledRgb[idx][1] = (uint8_t)((g * 115) >> 8);
  ledRgb[idx][2] = (uint8_t)((b * 115) >> 8);
}

void showWs2812() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  if (!rmtLedReady) return;
  static rmt_data_t buf[Config::LED_COUNT * 24];
  size_t pos = 0;
  for (uint8_t i = 0; i < Config::LED_COUNT; i++) {
    // WS2812B 为 GRB 顺序
    uint8_t grb[3] = {ledRgb[i][1], ledRgb[i][0], ledRgb[i][2]};
    for (uint8_t c = 0; c < 3; c++) {
      for (int8_t bit = 7; bit >= 0; bit--) {
        bool one = (grb[c] >> bit) & 1;
        buf[pos].level0 = 1;
        buf[pos].duration0 = one ? 8 : 4;  // 800ns / 400ns
        buf[pos].level1 = 0;
        buf[pos].duration1 = one ? 4 : 8;  // 400ns / 800ns
        pos++;
      }
    }
  }
  rmtWriteAsync(Config::LED_PIN, buf, pos);
#endif
}

void updateLeds() {
  uint32_t now = millis();
  if (now - lastLedTickMs < 33) return;
  lastLedTickMs = now;

  LedMode mode = robot.usePoseLed ? robot.poseLedOverride : robot.ledMode;
  bool eyesOn = (outputAngles[Config::FACEPLATE] < 15.0f) && (mode != LED_OFF);

  if (mode == LED_OFF) {
    for (uint8_t i = 0; i < Config::LED_COUNT; i++) setPixel(i, 0, 0, 0);
    showWs2812();
    return;
  }

  // 胸口方舟反应堆呼吸曲线
  float breath = 0.55f + 0.45f * sinf(now / 700.0f);
  uint8_t arcB = (uint8_t)(255 * breath);
  uint8_t arcG = (uint8_t)(190 * breath);
  uint8_t arcR = (uint8_t)(70 * breath);

  // 双眼：面罩闭合时亮冰白光，掀开面罩自动熄灭
  uint8_t eyeR = eyesOn ? 180 : 0;
  uint8_t eyeG = eyesOn ? 235 : 0;
  uint8_t eyeB = eyesOn ? 255 : 0;

  setPixel(0, arcR, arcG, arcB);
  setPixel(1, eyeR, eyeG, eyeB);
  setPixel(2, eyeR, eyeG, eyeB);
  setPixel(3, 0, 0, 0);
  setPixel(4, 0, 0, 0);

  if (mode == LED_REPULSOR_R) {
    float pulse = 0.7f + 0.3f * sinf(now / 65.0f);
    setPixel(0, 140, 230, 255);
    setPixel(4, (uint8_t)(220 * pulse), (uint8_t)(245 * pulse), 255);
  } else if (mode == LED_REPULSOR_BOTH) {
    float pulse = 0.75f + 0.25f * sinf(now / 55.0f);
    setPixel(0, 210, 245, 255);
    setPixel(3, (uint8_t)(230 * pulse), (uint8_t)(250 * pulse), 255);
    setPixel(4, (uint8_t)(230 * pulse), (uint8_t)(250 * pulse), 255);
  } else if (mode == LED_FLIGHT) {
    float flicker = ((now / 45) & 1) ? 1.0f : 0.55f;
    setPixel(0, (uint8_t)(160 * flicker), (uint8_t)(230 * flicker), 255);
    setPixel(3, (uint8_t)(150 * flicker), (uint8_t)(220 * flicker), 255);
    setPixel(4, (uint8_t)(150 * flicker), (uint8_t)(220 * flicker), 255);
  }
  showWs2812();
}

// ============================================================================
// 钢铁侠 10 路全关节招牌动作库
// 角度顺序：[L_HIP, R_HIP, L_ANKLE, R_ANKLE, L_SH, R_SH, L_OUT, R_OUT, HEAD, FACE]
// ============================================================================
struct MotionFrame {
  int8_t a[Config::SERVO_COUNT];
  uint16_t ms;
  LedMode led;
};
struct MotionClip {
  const MotionFrame* frames;
  uint8_t count;
};

#define MF(ms, led, a0, a1, a2, a3, a4, a5, a6, a7, a8, a9) {{a0, a1, a2, a3, a4, a5, a6, a7, a8, a9}, ms, led}

// 1: 立正归中
const MotionFrame POSE_STAND[] = {
  MF(450, LED_IDLE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
};
// 2: 右手掌心炮瞄准
const MotionFrame POSE_REPULSOR_R[] = {
  MF(420, LED_IDLE,       -10,  10, -8,  -8, -15,  65,  10,  15, -22,  0),
  MF(900, LED_REPULSOR_R, -10,  10, -8,  -8, -15,  68,  10,  18, -22,  0),
  MF(180, LED_REPULSOR_R, -12,  12, -8,  -8, -18,  55,  12,  15, -22,  0), // 后坐力微震
  MF(350, LED_IDLE,       -10,  10, -8,  -8, -15,  65,  10,  15, -22,  0),
  MF(500, LED_IDLE,         0,   0,  0,   0,   0,   0,   0,   0,   0,  0)
};
// 3: 双掌齐发
const MotionFrame POSE_REPULSOR_BOTH[] = {
  MF(450, LED_IDLE,          -8,  -8,  0,  0,  65,  65,  12,  12,  0,  0),
  MF(950, LED_REPULSOR_BOTH, -8,  -8,  0,  0,  68,  68,  16,  16,  0,  0),
  MF(200, LED_REPULSOR_BOTH, -12, -12, 0,  0,  52,  52,  18,  18,  0,  0),
  MF(500, LED_IDLE,           0,   0,  0,  0,   0,   0,   0,   0,  0,  0)
};
// 4: 飞行起飞姿态
const MotionFrame POSE_FLIGHT[] = {
  MF(480, LED_FLIGHT, -12, -12, 0, 0, -28, -28, 32, 32, 0, 0),
  MF(1200, LED_FLIGHT,-12, -12, 0, 0, -30, -30, 36, 36, 0, 0),
  MF(520, LED_IDLE,     0,   0, 0, 0,   0,   0,  0,  0, 0, 0)
};
// 5: 超级英雄半蹲摆拍
const MotionFrame POSE_HERO[] = {
  MF(460, LED_IDLE,       20, -18, 12, 12, -25,  60, 45, 25, -25,  0),
  MF(1100, LED_REPULSOR_R,20, -18, 12, 12, -25,  62, 48, 28, -25,  0),
  MF(520, LED_IDLE,        0,   0,  0,  0,   0,   0,  0,  0,   0,  0)
};
// 6: 面罩开合秀
const MotionFrame POSE_FACEPLATE[] = {
  MF(420, LED_IDLE, 0, 0, 0, 0, 0, 0, 10, 10,  15, 60),
  MF(850, LED_IDLE, 0, 0, 0, 0, 0, 0, 10, 10, -15, 60),
  MF(420, LED_IDLE, 0, 0, 0, 0, 0, 0,  0,  0,   0,  0),
  MF(500, LED_REPULSOR_BOTH, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
  MF(350, LED_IDLE, 0, 0, 0, 0, 0, 0,  0,  0,   0,  0)
};
// 7: 警觉扫描
const MotionFrame POSE_SCAN[] = {
  MF(360, LED_IDLE, 0, 0, 0, 0, 22, 22, 18, 18,  45, 0),
  MF(520, LED_IDLE, 0, 0, 0, 0, 22, 22, 18, 18, -45, 0),
  MF(420, LED_IDLE, 0, 0, 0, 0, 22, 22, 18, 18,  30, 0),
  MF(420, LED_IDLE, 0, 0, 0, 0,  0,  0,  0,  0,   0, 0)
};
// 8: 胜利敬礼
const MotionFrame POSE_SALUTE[] = {
  MF(420, LED_IDLE, 0, 0, 0, 0, 0, 68, 0, 58, -10, 0),
  MF(900, LED_IDLE, 0, 0, 0, 0, 0, 68, 0, 58, -10, 0),
  MF(460, LED_IDLE, 0, 0, 0, 0, 0,  0, 0,  0,   0, 0)
};
// 9: 原地踏步
const MotionFrame POSE_MARCH[] = {
  MF(300, LED_IDLE,  16, -12,  20,  20, -18,  22, 8, 8, 0, 0),
  MF(340, LED_IDLE, -12,  16, -20, -20,  22, -18, 8, 8, 0, 0),
  MF(340, LED_IDLE,  16, -12,  20,  20, -18,  22, 8, 8, 0, 0),
  MF(340, LED_IDLE, -12,  16, -20, -20,  22, -18, 8, 8, 0, 0),
  MF(380, LED_IDLE,   0,   0,   0,   0,   0,   0, 0, 0, 0, 0)
};
// 10: 全套战甲演示
const MotionFrame POSE_SHOWCASE[] = {
  MF(450, LED_IDLE,          0,   0,  0,  0,   0,   0,  8,  8,   0, 60),
  MF(650, LED_IDLE,          0,   0,  0,  0,   0,   0,  8,  8,   0,  0),
  MF(420, LED_IDLE,          0,   0,  0,  0,  18,  18, 16, 16,  40,  0),
  MF(450, LED_IDLE,          0,   0,  0,  0,  18,  18, 16, 16, -40,  0),
  MF(420, LED_REPULSOR_R,  -10,  10, -8, -8, -15,  68, 12, 18, -22,  0),
  MF(750, LED_REPULSOR_R,  -10,  10, -8, -8, -15,  68, 12, 18, -22,  0),
  MF(480, LED_REPULSOR_BOTH,-8,  -8,  0,  0,  68,  68, 16, 16,   0,  0),
  MF(800, LED_REPULSOR_BOTH,-8,  -8,  0,  0,  68,  68, 16, 16,   0,  0),
  MF(500, LED_FLIGHT,      -10, -10,  0,  0, -28, -28, 34, 34,   0,  0),
  MF(750, LED_FLIGHT,      -10, -10,  0,  0, -28, -28, 34, 34,   0,  0),
  MF(520, LED_IDLE,          0,   0,  0,  0,   0,   0,  0,  0,   0,  0)
};

const MotionClip MOTION_CLIPS[] = {
  {POSE_STAND,         sizeof(POSE_STAND) / sizeof(MotionFrame)},
  {POSE_REPULSOR_R,    sizeof(POSE_REPULSOR_R) / sizeof(MotionFrame)},
  {POSE_REPULSOR_BOTH, sizeof(POSE_REPULSOR_BOTH) / sizeof(MotionFrame)},
  {POSE_FLIGHT,        sizeof(POSE_FLIGHT) / sizeof(MotionFrame)},
  {POSE_HERO,          sizeof(POSE_HERO) / sizeof(MotionFrame)},
  {POSE_FACEPLATE,     sizeof(POSE_FACEPLATE) / sizeof(MotionFrame)},
  {POSE_SCAN,          sizeof(POSE_SCAN) / sizeof(MotionFrame)},
  {POSE_SALUTE,        sizeof(POSE_SALUTE) / sizeof(MotionFrame)},
  {POSE_MARCH,         sizeof(POSE_MARCH) / sizeof(MotionFrame)},
  {POSE_SHOWCASE,      sizeof(POSE_SHOWCASE) / sizeof(MotionFrame)}
};
constexpr uint8_t MOTION_CLIP_COUNT = sizeof(MOTION_CLIPS) / sizeof(MotionClip);

// ============================================================================
// 舵机 PWM 驱动与 NVS 参数管理
// ============================================================================
float readBatteryVoltage() {
  uint32_t mv = 0;
  for (uint8_t i = 0; i < 8; i++) mv += analogReadMilliVolts(Config::BATTERY_ADC);
  return (mv / 8000.0f) * Config::BATTERY_DIVIDER;
}

uint32_t usToDuty(uint16_t us) {
  const uint32_t maxDuty = (1UL << Config::SERVO_RESOLUTION) - 1;
  return (uint32_t)((uint64_t)us * maxDuty * Config::SERVO_FREQ / 1000000ULL);
}

void attachServoPwm(uint8_t ch) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(Config::SERVO_PINS[ch], Config::SERVO_FREQ, Config::SERVO_RESOLUTION);
#else
  ledcSetup(ch, Config::SERVO_FREQ, Config::SERVO_RESOLUTION);
  ledcAttachPin(Config::SERVO_PINS[ch], ch);
#endif
}

void writeServoPwm(uint8_t ch, uint32_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(Config::SERVO_PINS[ch], duty);
#else
  ledcWrite(ch, duty);
#endif
}

void writePhysicalAngle(uint8_t ch, float angle180, bool force = false) {
  if (ch >= Config::SERVO_COUNT) return;
  angle180 = constrain(angle180, 0.0f, 180.0f);
  uint16_t pulse = (uint16_t)lroundf(Config::SERVO_MIN_US + (angle180 / 180.0f) * (Config::SERVO_MAX_US - Config::SERVO_MIN_US));
  pulse = Config::SERVO_MIN_US + ((pulse - Config::SERVO_MIN_US) / Config::SERVO_PULSE_STEP_US) * Config::SERVO_PULSE_STEP_US;
  if (force || pulse != lastPulseUs[ch]) {
    lastPulseUs[ch] = pulse;
    writeServoPwm(ch, usToDuty(pulse));
  }
}

void writeServo(uint8_t idx, float logicalAngle) {
  if (idx >= Config::SERVO_COUNT) return;
  logicalAngle = constrain(logicalAngle, (float)jointMinAngles[idx], (float)jointMaxAngles[idx]);
  float a = servoReverse[idx] ? -logicalAngle : logicalAngle;
  a = constrain(a, -Config::MOTION_LIMIT_DEG, Config::MOTION_LIMIT_DEG);
  float angle180 = constrain(90.0f + a + servoOffsets[idx], 0.0f, 180.0f);
  writePhysicalAngle(channelMap[idx], angle180);
}

bool validMapping(const uint8_t* m) {
  bool used[Config::SERVO_COUNT] = {false};
  for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) {
    if (m[i] >= Config::SERVO_COUNT || used[m[i]]) return false;
    used[m[i]] = true;
  }
  return true;
}

void loadConfig() {
  memcpy(servoOffsets, Config::DEFAULT_OFFSETS, sizeof(servoOffsets));
  memcpy(jointMinAngles, Config::DEFAULT_MIN_ANGLES, sizeof(jointMinAngles));
  memcpy(jointMaxAngles, Config::DEFAULT_MAX_ANGLES, sizeof(jointMaxAngles));
  memcpy(channelMap, Config::DEFAULT_CHANNEL_MAP, sizeof(channelMap));
  memcpy(servoReverse, Config::DEFAULT_REVERSE, sizeof(servoReverse));

  preferences.begin("ironman", true);
  if (preferences.getBytesLength("offsets") == sizeof(servoOffsets))
    preferences.getBytes("offsets", servoOffsets, sizeof(servoOffsets));
  if (preferences.getBytesLength("mapping") == sizeof(channelMap)) {
    uint8_t tmp[Config::SERVO_COUNT];
    preferences.getBytes("mapping", tmp, sizeof(tmp));
    if (validMapping(tmp)) memcpy(channelMap, tmp, sizeof(channelMap));
  }
  if (preferences.getBytesLength("reverse") == sizeof(servoReverse)) {
    uint8_t tmp[Config::SERVO_COUNT];
    preferences.getBytes("reverse", tmp, sizeof(tmp));
    bool ok = true;
    for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) if (tmp[i] > 1) ok = false;
    if (ok) memcpy(servoReverse, tmp, sizeof(servoReverse));
  }
  preferences.end();
}

bool saveConfig() {
  preferences.begin("ironman", false);
  bool ok = (preferences.putBytes("offsets", servoOffsets, sizeof(servoOffsets)) == sizeof(servoOffsets)) &&
            (preferences.putBytes("mapping", channelMap, sizeof(channelMap)) == sizeof(channelMap)) &&
            (preferences.putBytes("reverse", servoReverse, sizeof(servoReverse)) == sizeof(servoReverse));
  preferences.end();
  return ok;
}

void initServos() {
  loadConfig();
  // 错峰上电归中（每路间隔 80ms），防止 10 路同时拉电流触发 5V/3A 掉压
  for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) {
    attachServoPwm(i);
    writeServo(i, 0);
    delay(80);
  }
}

// ============================================================================
// 五次平滑插值、4DOF 双足步态与动作播放器
// ============================================================================
float smoothQuintic(float t) {
  t = constrain(t, 0.0f, 1.0f);
  return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

void cancelPose() {
  activePose = 0;
  activePoseFrame = 0;
  robot.usePoseLed = false;
}

void startPose(uint8_t id) {
  activePose = id;
  activePoseFrame = 0;
  poseFrameStartMs = millis();
  for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) poseFrameStart[i] = outputAngles[i];
}

void requestMove(MoveDirection d) {
  if (robot.calibrating && d != MOVE_STOP) return;
  if (d != robot.requestedMove) {
    for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) moveStartAngles[i] = outputAngles[i];
    moveTransStartMs = millis();
    if (d == MOVE_STOP) stoppingMotion = true;
    else {
      stoppingMotion = false;
      robot.activeMove = d;
    }
  }
  robot.requestedMove = d;
}

bool computePoseTargets() {
  if (!activePose) return false;
  const MotionClip& clip = MOTION_CLIPS[activePose - 1];
  while (activePoseFrame < clip.count) {
    const MotionFrame& f = clip.frames[activePoseFrame];
    robot.usePoseLed = true;
    robot.poseLedOverride = f.led;
    uint32_t dur = max(60UL, (uint32_t)f.ms * 100UL / robot.actionTempo);
    uint32_t elapsed = millis() - poseFrameStartMs;
    if (elapsed < dur) {
      float e = smoothQuintic((float)elapsed / dur);
      for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) {
        targetAngles[i] = poseFrameStart[i] + (f.a[i] - poseFrameStart[i]) * e;
      }
      return true;
    }
    for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) poseFrameStart[i] = f.a[i];
    poseFrameStartMs += dur;
    activePoseFrame++;
  }
  cancelPose();
  return false;
}

void computeBipedGait(float dt) {
  if (robot.requestedMove == MOVE_STOP) {
    if (stoppingMotion) {
      float t = (millis() - moveTransStartMs) / 280.0f;
      if (t >= 1.0f) {
        stoppingMotion = false;
        robot.activeMove = MOVE_STOP;
        for (uint8_t i = 0; i < 8; i++) targetAngles[i] = 0;
      } else {
        float e = smoothQuintic(t);
        for (uint8_t i = 0; i < 8; i++) targetAngles[i] = moveStartAngles[i] * (1.0f - e);
      }
    } else {
      for (uint8_t i = 0; i < 8; i++) targetAngles[i] = 0;
    }
    targetAngles[Config::HEAD_YAW] = robot.headYaw;
    targetAngles[Config::FACEPLATE] = robot.faceplate;
    return;
  }

  gaitPhase += dt / robot.gaitPeriod;
  while (gaitPhase >= 1.0f) gaitPhase -= 1.0f;

  // 经典 4DOF 双足正弦-相位差步态（踝关节超前髋关节 90° 完成重心转移）
  float w = 2.0f * PI * gaitPhase;
  float tilt = 22.0f * sinf(w);          // 踝侧倾转移重心
  float stride = 20.0f * cosf(w);        // 髋前后迈步
  float armSwing = 18.0f * cosf(w);      // 双臂反向自然摆动

  float lHip = 0, rHip = 0;
  if (robot.activeMove == MOVE_FORWARD)       { lHip =  stride; rHip = -stride; }
  else if (robot.activeMove == MOVE_BACKWARD) { lHip = -stride; rHip =  stride; }
  else if (robot.activeMove == MOVE_LEFT)     { lHip = -stride * 0.6f; rHip =  stride * 1.1f; }
  else if (robot.activeMove == MOVE_RIGHT)    { lHip =  stride * 1.1f; rHip = -stride * 0.6f; }

  float raw[8] = {
    lHip, rHip,
    tilt, tilt,
    -armSwing, armSwing,
    8.0f, 8.0f
  };

  float blend = smoothQuintic((millis() - moveTransStartMs) / 280.0f);
  for (uint8_t i = 0; i < 8; i++) {
    targetAngles[i] = moveStartAngles[i] + (raw[i] - moveStartAngles[i]) * blend;
  }
  targetAngles[Config::HEAD_YAW] = robot.headYaw;
  targetAngles[Config::FACEPLATE] = robot.faceplate;
}

void updateServos(float dt) {
  if (robot.calibrating) {
    for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) {
      outputAngles[i] = calPreviewAngles[i];
      writeServo(i, outputAngles[i]);
    }
    return;
  }
  if (!computePoseTargets()) computeBipedGait(dt);
  for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) {
    outputAngles[i] = targetAngles[i];
    writeServo(i, outputAngles[i]);
  }
}

bool updatePwmTest() {
  if (pwmTestChannel < 0) return false;
  uint32_t elapsed = millis() - pwmTestStartMs;
  if (elapsed >= 1400) {
    writePhysicalAngle(pwmTestChannel, 90, true);
    pwmTestChannel = -1;
    return false;
  }
  float a = 90.0f + 14.0f * sinf(2.0f * PI * elapsed / 700.0f);
  writePhysicalAngle(pwmTestChannel, a, true);
  return true;
}

// ============================================================================
// Web API 路由
// ============================================================================
String arrJson(const int8_t* v) {
  String s = "[";
  for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) { if (i) s += ","; s += String(v[i]); }
  return s + "]";
}
String arrJsonU8(const uint8_t* v) {
  String s = "[";
  for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) { if (i) s += ","; s += String(v[i]); }
  return s + "]";
}
void sendOk(const String& extra = "") {
  String j = "{\"ok\":true";
  if (extra.length()) j += "," + extra;
  j += "}";
  server.send(200, "application/json; charset=utf-8", j);
}

void enterCal() {
  cancelPose();
  robot.calibrating = true;
  requestMove(MOVE_STOP);
  for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) {
    targetAngles[i] = 0; outputAngles[i] = 0; calPreviewAngles[i] = 0;
  }
}

void exitCal() {
  pwmTestChannel = -1;
  robot.calibrating = false;
  for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) writeServo(i, 0);
}

bool parseI8List(String s, int low, int high, int8_t* out) {
  int start = 0;
  for (int i = 0; i < Config::SERVO_COUNT; i++) {
    int comma = s.indexOf(',', start);
    if (i < Config::SERVO_COUNT - 1 && comma < 0) return false;
    String p = comma < 0 ? s.substring(start) : s.substring(start, comma);
    if (!p.length()) return false;
    int v = p.toInt();
    if (v < low || v > high) return false;
    out[i] = (int8_t)v;
    start = comma + 1;
  }
  return true;
}

bool parseU8List(String s, int low, int high, uint8_t* out) {
  int start = 0;
  for (int i = 0; i < Config::SERVO_COUNT; i++) {
    int comma = s.indexOf(',', start);
    if (i < Config::SERVO_COUNT - 1 && comma < 0) return false;
    String p = comma < 0 ? s.substring(start) : s.substring(start, comma);
    if (!p.length()) return false;
    int v = p.toInt();
    if (v < low || v > high) return false;
    out[i] = (uint8_t)v;
    start = comma + 1;
  }
  return true;
}

void setupServer() {
  server.on("/", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
  });
  server.on("/api/state", HTTP_GET, []() {
    String j = "{\"ok\":true,\"ap\":\"" + apName + "\",\"ip\":\"" + WiFi.softAPIP().toString() +
               "\",\"battery\":" + String(readBatteryVoltage(), 2) +
               ",\"calibrating\":" + String(robot.calibrating ? "true" : "false") +
               ",\"offsets\":" + arrJson(servoOffsets) +
               ",\"mapping\":" + arrJsonU8(channelMap) +
               ",\"reverse\":" + arrJsonU8(servoReverse) + "}";
    server.send(200, "application/json; charset=utf-8", j);
  });
  server.on("/api/move", HTTP_GET, []() {
    pwmTestChannel = -1; cancelPose(); robot.calibrating = false;
    robot.lastPhoneCmdMs = millis();
    String d = server.arg("dir");
    if (d == "forward") requestMove(MOVE_FORWARD);
    else if (d == "backward") requestMove(MOVE_BACKWARD);
    else if (d == "left") requestMove(MOVE_LEFT);
    else if (d == "right") requestMove(MOVE_RIGHT);
    else requestMove(MOVE_STOP);
    sendOk();
  });
  server.on("/api/speed", HTTP_GET, []() {
    robot.gaitPeriod = constrain(server.arg("period").toFloat(), Config::GAIT_PERIOD_MIN, Config::GAIT_PERIOD_MAX);
    sendOk();
  });
  server.on("/api/tempo", HTTP_GET, []() {
    robot.actionTempo = (uint16_t)constrain(server.arg("percent").toInt(), 50, 200);
    sendOk();
  });
  server.on("/api/pose", HTTP_GET, []() {
    int id = server.arg("id").toInt();
    if (id < 1 || id > MOTION_CLIP_COUNT || robot.calibrating) {
      server.send(400, "application/json", "{\"ok\":false}");
      return;
    }
    pwmTestChannel = -1;
    requestMove(MOVE_STOP);
    startPose((uint8_t)id);
    sendOk();
  });
  server.on("/api/head", HTTP_GET, []() {
    cancelPose();
    robot.headYaw = constrain(server.arg("yaw").toInt(), -55, 55);
    robot.faceplate = constrain(server.arg("face").toInt(), 0, 60);
    sendOk();
  });
  server.on("/api/led", HTTP_GET, []() {
    int m = constrain(server.arg("mode").toInt(), 0, 4);
    robot.ledMode = (LedMode)m;
    robot.usePoseLed = false;
    sendOk();
  });
  server.on("/api/cal/start", HTTP_GET, []() { enterCal(); sendOk(); });
  server.on("/api/cal/end", HTTP_GET, []() { exitCal(); sendOk(); });
  server.on("/api/cal/preview", HTTP_GET, []() {
    enterCal();
    int i = server.arg("servo").toInt();
    int v = server.arg("offset").toInt();
    if (i < 0 || i >= Config::SERVO_COUNT || v < -25 || v > 25) {
      server.send(400, "application/json", "{\"ok\":false}");
      return;
    }
    servoOffsets[i] = (int8_t)v;
    calPreviewAngles[i] = 0;
    sendOk();
  });
  server.on("/api/cal/test", HTTP_GET, []() {
    enterCal();
    int ch = server.arg("ch").toInt();
    if (ch < 0 || ch >= Config::SERVO_COUNT) {
      server.send(400, "application/json", "{\"ok\":false}");
      return;
    }
    for (uint8_t i = 0; i < Config::SERVO_COUNT; i++) writePhysicalAngle(i, 90, true);
    pwmTestChannel = (int8_t)ch;
    pwmTestStartMs = millis();
    sendOk();
  });
  server.on("/api/cal/save", HTTP_GET, []() {
    enterCal();
    int8_t off[Config::SERVO_COUNT];
    uint8_t mp[Config::SERVO_COUNT], rv[Config::SERVO_COUNT];
    if (!parseI8List(server.arg("offsets"), -25, 25, off) ||
        !parseU8List(server.arg("map"), 0, Config::SERVO_COUNT - 1, mp) || !validMapping(mp) ||
        !parseU8List(server.arg("rev"), 0, 1, rv)) {
      server.send(400, "application/json", "{\"ok\":false}");
      return;
    }
    memcpy(servoOffsets, off, sizeof(off));
    memcpy(channelMap, mp, sizeof(mp));
    memcpy(servoReverse, rv, sizeof(rv));
    sendOk(String("\"saved\":") + (saveConfig() ? "true" : "false"));
  });
  server.on("/api/cal/reset", HTTP_GET, []() {
    enterCal();
    memcpy(servoOffsets, Config::DEFAULT_OFFSETS, sizeof(servoOffsets));
    memcpy(channelMap, Config::DEFAULT_CHANNEL_MAP, sizeof(channelMap));
    memcpy(servoReverse, Config::DEFAULT_REVERSE, sizeof(servoReverse));
    saveConfig();
    sendOk("\"offsets\":" + arrJson(servoOffsets) + ",\"mapping\":" + arrJsonU8(channelMap) + ",\"reverse\":" + arrJsonU8(servoReverse));
  });
  auto redir = []() {
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, "text/plain", "");
  };
  server.on("/generate_204", HTTP_ANY, redir);
  server.on("/hotspot-detect.html", HTTP_ANY, redir);
  server.onNotFound(redir);
  server.begin();
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== IRON MAN MARK-85 Controller v1.0 ===");
  pinMode(Config::STATUS_LED, OUTPUT);
  digitalWrite(Config::STATUS_LED, LOW);
  analogReadResolution(12);
  analogSetPinAttenuation(Config::BATTERY_ADC, ADC_11db);

  initWs2812();
  initServos();

  uint64_t id = ESP.getEfuseMac();
  char suffix[7];
  snprintf(suffix, sizeof(suffix), "%06llX", id & 0xFFFFFFULL);
  apName = String(Config::AP_NAME_PREFIX) + suffix;

  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);
  WiFi.softAP(apName.c_str(), nullptr, 6, 0, 2);
  delay(100);
  dnsServer.start(Config::DNS_PORT, "*", WiFi.softAPIP());
  MDNS.begin("ironman");
  MDNS.addService("http", "tcp", Config::HTTP_PORT);
  setupServer();

  robot.lastPhoneCmdMs = millis();
  Serial.printf("AP: %s (OPEN) | URL: http://%s | Battery: %.2fV\n",
                apName.c_str(), WiFi.softAPIP().toString().c_str(), readBatteryVoltage());
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();

  if (robot.requestedMove != MOVE_STOP && millis() - robot.lastPhoneCmdMs > Config::PHONE_WATCHDOG_MS) {
    requestMove(MOVE_STOP);
  }

  uint32_t now = millis();
  if (now - lastControlTickMs >= Config::CONTROL_TICK_MS) {
    float dt = (now - lastControlTickMs) / 1000.0f;
    lastControlTickMs = now;
    if (!updatePwmTest()) updateServos(fminf(dt, 0.05f));
  }

  updateLeds();
  // 板载蓝色状态灯双闪心跳
  uint32_t ph = now % 2000;
  digitalWrite(Config::STATUS_LED, (ph < 80 || (ph >= 220 && ph < 300)) ? HIGH : LOW);
  delay(1);
}
