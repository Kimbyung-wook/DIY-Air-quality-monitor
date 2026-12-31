// 2.4" SPI TFT (240×320) + XPT2046 터치 LovyanGFX 설정.
//
// 판매 페이지 표기는 "ILI9341 ST7789 480*320 240*320 Drive" (여러 모델 묶음 표기).
// 2.4"는 240×320이고 컨트롤러는 ILI9341 또는 ST7789 → 부팅 때 ID를 읽어 자동 선택한다.
//   - 자동 판별은 MISO(TFT SDO → PIN_SPI_MISO, NodeMCU-32S GPIO 19)가 연결돼 있어야 함. 안 되면 기본 ILI9341
//   - 강제 지정: build_flags에 -DAQ_TFT_FORCE_ST7789 또는 -DAQ_TFT_FORCE_ILI9341
//   - 설정 tft_panel·tft_invert (0.4.2, 메뉴·API, 재부팅 때): detectPanel(panel, invert). 빌드 강제값이 있으면 그 항목은 무시
// 색이 이상하면 build_flags로 고친다 (env:tfttest의 '패널' 화면에서 확인):
//   -DAQ_TFT_INVERT_FLIP=1  검정 배경이 흰색으로 보일 때 (색 반전 뒤집기)
//   -DAQ_TFT_BGR=1          빨강이 파랑으로 보일 때 (RGB/BGR 순서)
// 화면 방향: AQ_TFT_ROTATION (LovyanGFX setRotation 값, 기본 2 = 세로 180°).
//   케이스 초안 4는 모듈을 180° 돌려 달아 핀헤더가 위 (원래 핀헤더는 아래 짧은 변) → 기본 2.
//   실물에서 글자가 거꾸로면 메뉴 › 화면 › 화면 돌리기 (설정 screen_flip, 재부팅 없음). 터치 좌표도 같은 회전을 따름
//   (보정값은 회전과 무관하게 저장되지만, 어긋나면 env:tfttest에서 다시 보정)
// 터치(XPT2046)는 -DAQ_USE_TOUCH=1일 때 켬: env:esp32(메인, 입력은 터치만)·esp32_tfttest·esp32s3·tfttest·nodemcu.
// SPI 호스트(AQ_SPI_HOST)·백라이트 PWM 유무(AQ_TFT_HAS_LIGHT)는 board.h (pins.h가 포함): NodeMCU-32S는 VSPI, 옛 S3는 SPI2.
// ESP8266(NodeMCU 임시 시험, env:nodemcu)도 같은 클래스를 쓴다: HSPI 고정 핀, 백라이트 PWM 없음(LED → 3V),
// RESET 핀 없음(RESET → 3V, PIN_TFT_RST = -1이면 리셋 펄스 생략).
#pragma once

#include <Arduino.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "board.h"
#include "panel_id.h"
#include "pins.h"

#ifndef AQ_USE_TOUCH
#define AQ_USE_TOUCH 0
#endif
#ifndef AQ_TFT_INVERT_FLIP
#define AQ_TFT_INVERT_FLIP 0
#endif
#ifndef AQ_TFT_BGR
#define AQ_TFT_BGR 0
#endif
#ifndef AQ_TFT_ROTATION
#define AQ_TFT_ROTATION 2
#endif
static_assert(AQ_TFT_ROTATION == 0 || AQ_TFT_ROTATION == 2, "세로 화면만 지원: AQ_TFT_ROTATION은 0 또는 2");

// AQ_TFT_HAS_LIGHT = 0 (AQ_BACKLIGHT_PWM=0: LED 핀을 3.3V에 고정한 배선, 또는 ESP8266)이면 PIN_TFT_BL을 쓰지 않음 (board.h)

class AqDisplay : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 ili9341_;
  lgfx::Panel_ST7789 st7789_;
  lgfx::Bus_SPI bus_;
#if AQ_TFT_HAS_LIGHT
  lgfx::Light_PWM light_;
#endif
#if AQ_USE_TOUCH
  lgfx::Touch_XPT2046 touch_;
#endif
  ui::PanelKind detected_ = ui::PanelKind::Unknown;
  ui::PanelKind selected_ = ui::PanelKind::ILI9341;
  uint32_t rddid_ = 0, rddst_ = 0;

  void configPanel(lgfx::Panel_LCD& p, bool invert) {
    p.setBus(&bus_);
    auto cfg = p.config();
    cfg.pin_cs = PIN_TFT_CS;
    cfg.pin_rst = PIN_TFT_RST;
    cfg.pin_busy = -1;
    cfg.panel_width = 240;
    cfg.panel_height = 320;
    cfg.offset_x = 0;
    cfg.offset_y = 0;
    cfg.offset_rotation = 0;
    cfg.dummy_read_pixel = 8;
    cfg.dummy_read_bits = 1;
    cfg.readable = true;
    cfg.invert = AQ_TFT_INVERT_FLIP ? !invert : invert;
    cfg.rgb_order = AQ_TFT_BGR != 0;
    cfg.dlen_16bit = false;
    cfg.bus_shared = true;  // 터치와 SPI 공유
    p.config(cfg);
#if AQ_TFT_HAS_LIGHT
    p.setLight(&light_);
#endif
#if AQ_USE_TOUCH
    p.setTouch(&touch_);
#endif
  }

  // 패널 명령 cmd를 보내고 4바이트를 읽는다 (첫 바이트가 하위 8비트). LovyanGFX 자동 감지와 같은 순서.
  uint32_t readId(uint8_t cmd) {
    bus_.beginTransaction();
    digitalWrite(PIN_TFT_CS, HIGH);
    bus_.writeCommand(0, 8);  // NOP
    bus_.wait();
    digitalWrite(PIN_TFT_CS, LOW);
    bus_.writeCommand(cmd, 8);
    uint32_t res = 0;
#if defined(ARDUINO_ARCH_ESP8266)
    // ESP8266 Bus_SPI는 더미 비트 지정이 없음 → 5바이트를 읽어 앞 1비트(더미)를 버린다
    bus_.beginRead();
    uint8_t raw[5];
    for (uint8_t& r : raw) r = static_cast<uint8_t>(bus_.readData(8));
    for (int i = 0; i < 4; ++i)
      res |= static_cast<uint32_t>(static_cast<uint8_t>((raw[i] << 1) | (raw[i + 1] >> 7))) << (i * 8);
#else
    bus_.beginRead(1);  // 더미 1비트
    for (int i = 0; i < 4; ++i) res |= (bus_.readData(8) & 0xFF) << (i * 8);
#endif
    bus_.endTransaction();
    digitalWrite(PIN_TFT_CS, HIGH);
    return res;
  }

 public:
  AqDisplay() {
    {
      auto cfg = bus_.config();
#if !defined(ARDUINO_ARCH_ESP8266)
      cfg.spi_host = AQ_SPI_HOST;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
#endif
      cfg.spi_mode = 0;
      cfg.freq_write = 40000000;  // 배선이 길어 화면이 깨지면 20MHz로
      cfg.freq_read = 8000000;
      cfg.spi_3wire = false;  // ESP8266 기본값은 true라 꼭 지정
      cfg.pin_sclk = PIN_TFT_SCK;
      cfg.pin_mosi = PIN_TFT_MOSI;
      cfg.pin_miso = PIN_SPI_MISO;
      cfg.pin_dc = PIN_TFT_DC;
      bus_.config(cfg);
    }
#if AQ_TFT_HAS_LIGHT
    {
      auto cfg = light_.config();
      cfg.pin_bl = PIN_TFT_BL;
      cfg.invert = false;
      cfg.freq = 20000;  // 가청 대역 밖
      cfg.pwm_channel = 7;
      light_.config(cfg);
    }
#endif
#if AQ_USE_TOUCH
    {
      auto cfg = touch_.config();
      cfg.x_min = 300;  // 보정 필요 (실측)
      cfg.x_max = 3900;
      cfg.y_min = 200;
      cfg.y_max = 3800;
      cfg.pin_int = PIN_TOUCH_IRQ;
      cfg.bus_shared = true;
      cfg.offset_rotation = 0;
#if !defined(ARDUINO_ARCH_ESP8266)
      cfg.spi_host = AQ_SPI_HOST;
#endif
      cfg.freq = 2000000;
      cfg.pin_sclk = PIN_TFT_SCK;
      cfg.pin_mosi = PIN_TFT_MOSI;
      cfg.pin_miso = PIN_SPI_MISO;
      cfg.pin_cs = PIN_TOUCH_CS;
      touch_.config(cfg);
    }
#endif
    configPanel(ili9341_, false);
    configPanel(st7789_, true);  // ST7789 모듈은 대부분 색 반전 켜야 정상
    setPanel(&ili9341_);
  }

  // init() 전에 한 번 호출. 패널 ID를 읽어 컨트롤러를 고른다.
  // want_panel: 0 자동 / 1 ILI9341 / 2 ST7789, want_invert: 0 자동 / 1 끔 / 2 켬 (cfg::kTft*, 설정 0.4.2)
  ui::PanelKind detectPanel(int want_panel = 0, int want_invert = 0) {
    pinMode(PIN_TOUCH_CS, OUTPUT);  // 터치 칩이 MISO를 잡지 않게
    digitalWrite(PIN_TOUCH_CS, HIGH);
    pinMode(PIN_TFT_CS, OUTPUT);
    digitalWrite(PIN_TFT_CS, HIGH);
    if (PIN_TFT_RST >= 0) {
      pinMode(PIN_TFT_RST, OUTPUT);
      digitalWrite(PIN_TFT_RST, LOW);
      delay(10);
      digitalWrite(PIN_TFT_RST, HIGH);
    }
    delay(120);  // 전원 투입 직후 패널 준비 시간

    if (bus_.init()) {
      // 전원 직후 한 번 잘못 읽어도 다른 칩으로 고르지 않게 최대 3번
      for (int i = 0; i < 3 && detected_ == ui::PanelKind::Unknown; ++i) {
        if (i > 0) delay(20);
        rddid_ = readId(0x04);
        rddst_ = readId(0x09);
        detected_ = ui::classifyPanel(rddid_, rddst_);
      }
      bus_.release();
    }

#if defined(AQ_TFT_FORCE_ST7789)
    selected_ = ui::PanelKind::ST7789;
#elif defined(AQ_TFT_FORCE_ILI9341)
    selected_ = ui::PanelKind::ILI9341;
#else
    if (want_panel == 1) selected_ = ui::PanelKind::ILI9341;
    else if (want_panel == 2) selected_ = ui::PanelKind::ST7789;
    else selected_ = detected_ == ui::PanelKind::Unknown ? ui::PanelKind::ILI9341 : detected_;
    if (selected_ == ui::PanelKind::ST7789) configPanel(st7789_, ui::st7789NeedsInvert(rddid_));
#endif
#if !AQ_TFT_INVERT_FLIP
    if (want_invert == 1 || want_invert == 2) {  // 설정 색 반전 = 최종 값 (빌드 뒤집기가 없을 때만)
      configPanel(selected_ == ui::PanelKind::ST7789 ? static_cast<lgfx::Panel_LCD&>(st7789_) : ili9341_, want_invert == 2);
    }
#endif
    if (selected_ == ui::PanelKind::ST7789) setPanel(&st7789_);
    else setPanel(&ili9341_);
    return selected_;
  }

  ui::PanelKind detectedPanel() const { return detected_; }
  ui::PanelKind selectedPanel() const { return selected_; }
  uint32_t rddid() const { return rddid_; }
  uint32_t rddst() const { return rddst_; }
};
