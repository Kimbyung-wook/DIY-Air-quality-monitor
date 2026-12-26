#include "storage/evlog_store.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <string.h>
#include <sys/stat.h>

namespace storage {

namespace {

bool exists(const char* path) {
  char full[48];
  snprintf(full, sizeof full, "/littlefs%s", path);
  struct stat st;
  return stat(full, &st) == 0;
}

// 읽기 파일 하나를 열어 둔 채 이어 읽음 (Logger::read가 칸마다 readAt을 부름)
class EvFs : public evlog::FileIo {
 public:
  bool size(const char* path, size_t* n) override {
    if (!exists(path)) return false;
    File f = LittleFS.open(path, "r");
    if (!f) return false;
    *n = f.size();
    f.close();
    return true;
  }
  size_t readAt(const char* path, size_t pos, uint8_t* buf, size_t n) override {
    if (!r_ || r_path_ != path) {
      closeRead();
      if (!exists(path)) return 0;
      r_ = LittleFS.open(path, "r");
      if (!r_) return 0;
      r_path_ = path;
    }
    if (!r_.seek(pos)) return 0;
    return r_.read(buf, n);
  }
  bool append(const char* path, const uint8_t* buf, size_t n) override {
    if (r_path_ == path) closeRead();
    File f = LittleFS.open(path, "a");
    if (!f) return false;
    const size_t w = f.write(buf, n);
    f.close();
    return w == n;
  }
  bool remove(const char* path) override {
    if (r_path_ == path) closeRead();
    return !exists(path) || LittleFS.remove(path);
  }

 private:
  void closeRead() {
    if (r_) r_.close();
    r_path_ = nullptr;
  }
  File r_;
  const char* r_path_ = nullptr;  // evlog::kFiles 포인터 그대로 비교
};

// NVS "aqevlog"/"p": 버전 1바이트 + 필드 (상태 셋·회차) (설정 blob과 따로: 공장 초기화 때 지움)
struct Blob {
  uint8_t ver;
  uint8_t state;     // evlog::LogState
  uint16_t session;
  uint32_t started_epoch, run_s, alive_epoch, alive_uptime_s, alive_boot;
};
const uint8_t kBlobVer = 2;

class EvNvs : public evlog::StateStore {
 public:
  bool load(evlog::Persist* p) override {
    Preferences pr;
    if (!pr.begin("aqevlog", true)) return false;
    Blob b;
    const size_t n = pr.getBytes("p", &b, sizeof b);
    pr.end();
    if (n != sizeof b || b.ver != kBlobVer) return false;
    p->state = b.state <= 2 ? static_cast<evlog::LogState>(b.state) : evlog::LogState::Off;
    p->session = b.session;
    p->started_epoch = b.started_epoch;
    p->run_s = b.run_s;
    p->alive.epoch = b.alive_epoch;
    p->alive.uptime_s = b.alive_uptime_s;
    p->alive.boot = b.alive_boot;
    return true;
  }
  bool save(const evlog::Persist& p) override {
    Blob b;
    memset(&b, 0, sizeof b);
    b.ver = kBlobVer;
    b.state = static_cast<uint8_t>(p.state);
    b.session = p.session;
    b.started_epoch = p.started_epoch;
    b.run_s = p.run_s;
    b.alive_epoch = p.alive.epoch;
    b.alive_uptime_s = p.alive.uptime_s;
    b.alive_boot = p.alive.boot;
    Preferences pr;
    if (!pr.begin("aqevlog", false)) return false;
    const bool ok = pr.putBytes("p", &b, sizeof b) == sizeof b;
    pr.end();
    return ok;
  }
  void clear() override {
    Preferences pr;
    if (pr.begin("aqevlog", false)) {
      pr.clear();
      pr.end();
    }
  }
};

EvFs g_io;
EvNvs g_store;

}  // namespace

evlog::FileIo* evlogIo() { return &g_io; }
evlog::StateStore* evlogStore() { return &g_store; }

}  // namespace storage
