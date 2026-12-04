// 그래프 기록 파일 정리 (REQ-DATA-03). 하드웨어 무관, native 테스트: test/test_history
//
// 기록 파일(/h24.bin, /h30.bin)은 Record(kRecordSize B)를 덧붙이기만 한다. 기록이 2·keep개를 넘으면
// 마지막 keep개만 임시 파일에 작은 버퍼로 나눠 복사한 뒤 원래 이름으로 바꾼다 (큰 malloc 없음).
// 파일 접근은 FileIo로 감싸 기기에서는 LittleFS, 시험에서는 메모리 가짜 파일을 쓴다.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace hist {

class FileIo {
 public:
  virtual ~FileIo() {}
  // 읽기 파일 하나, 쓰기 파일 하나를 동시에 연다
  virtual bool openRead(const char* path, size_t* size) = 0;  // 없으면 false
  virtual bool seekRead(size_t pos) = 0;
  virtual size_t read(uint8_t* buf, size_t n) = 0;
  virtual void closeRead() = 0;
  virtual bool openWrite(const char* path) = 0;  // 새로 만들기 (있으면 비움)
  virtual size_t write(const uint8_t* buf, size_t n) = 0;
  virtual void closeWrite() = 0;
  virtual bool exists(const char* path) = 0;
  virtual bool remove(const char* path) = 0;
  virtual bool rename(const char* from, const char* to) = 0;
};

enum class CompactResult : uint8_t {
  kNotNeeded,  // 파일 없음 또는 기록 2·keep개 이하
  kDone,
  kReadFail,   // 원래 파일은 그대로
  kWriteFail,  // 원래 파일은 그대로, 임시 파일 지움
  kRenameFail, // 원래 파일을 지웠는데 이름 바꾸기 실패 (임시 파일에 기록 남음, 다음 정리 때 복구)
};

const char* compactResultText(CompactResult r);

// path의 기록이 2·keep개를 넘으면 마지막 keep개만 남긴다. buf = 복사용 작은 버퍼 (record_size의 배수가 아니어도 됨).
// 시작할 때 path가 없고 tmp만 있으면 (이전 정리가 이름 바꾸기 전에 끊김) tmp를 path로 되돌린다.
// before/after = 정리 전·후 기록 수 (nullptr 가능)
CompactResult compactRecords(FileIo& io, const char* path, const char* tmp, size_t record_size, size_t keep,
                             uint8_t* buf, size_t buf_len, size_t* before = nullptr, size_t* after = nullptr);

}  // namespace hist
