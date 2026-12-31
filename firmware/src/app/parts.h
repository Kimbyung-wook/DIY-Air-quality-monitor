// main.cpp가 만든 객체 묶음 (R8: main은 객체 만들기·setup·loop 순서만). app 모듈은 part::이름()으로 씀.
// 객체의 주인은 main (만들고 setup에서 이어 줌). 각 객체를 바꾸는 곳은 그 객체 머리말과 app 모듈 머리말에 적음.
// setParts는 setup 맨 앞에서 한 번. hub는 setup이 센서를 만든 뒤에 채움 (loop·API·화면 그리기는 모두 그 뒤)
#pragma once

#include "app/evlog_ctl.h"
#include "app/settings_ctl.h"
#include "display/lgfx_config.h"
#include "menu.h"
#include "power_monitor.h"
#include "sensor_hub.h"
#include "storage/storage.h"
#include "ui_logic.h"
#include "voltage_history.h"
#include "voltage_raw.h"

namespace app {

struct Parts {
  AqDisplay* lcd;
  lgfx::LGFX_Sprite* canvas;  // 전체 화면 버퍼 (lcd에 붙음)
  SettingsCtl* settings;
  sensors::SensorHub* hub;  // setup이 센서를 만든 뒤 (sensors::setupSensors의 정적 객체, 다시 바뀌지 않음)
  ui::Menu* menu;
  ui::ScreenPower* screen;
  EvlogCtl* evlog;
  ui::HubLink* hub_link;
  power::Channel* v5;
  power::Channel* v33;
  power::VoltageHistory* volts;
  power::VoltageRaw* volt_raw;
  const storage::BootInfo* boot;
  const char* fw_version;
};

void setParts(Parts* p);
Parts& parts();

namespace part {
inline AqDisplay& lcd() { return *parts().lcd; }
inline lgfx::LGFX_Sprite& canvas() { return *parts().canvas; }
inline SettingsCtl& settings() { return *parts().settings; }
inline sensors::SensorHub& hub() { return *parts().hub; }
inline ui::Menu& menu() { return *parts().menu; }
inline ui::ScreenPower& screenPower() { return *parts().screen; }
inline EvlogCtl& evlog() { return *parts().evlog; }
inline ui::HubLink& hubLink() { return *parts().hub_link; }
inline power::Channel& v5() { return *parts().v5; }
inline power::Channel& v33() { return *parts().v33; }
inline power::VoltageHistory& volts() { return *parts().volts; }
inline power::VoltageRaw& voltRaw() { return *parts().volt_raw; }
inline const storage::BootInfo& boot() { return *parts().boot; }
}  // namespace part

}  // namespace app
