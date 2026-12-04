#include "history_compact.h"

namespace hist {

const char* compactResultText(CompactResult r) {
  switch (r) {
    case CompactResult::kNotNeeded: return "필요 없음";
    case CompactResult::kDone: return "완료";
    case CompactResult::kReadFail: return "읽기 실패";
    case CompactResult::kWriteFail: return "쓰기 실패";
    case CompactResult::kRenameFail: return "이름 바꾸기 실패";
  }
  return "?";
}

CompactResult compactRecords(FileIo& io, const char* path, const char* tmp, size_t record_size, size_t keep,
                             uint8_t* buf, size_t buf_len, size_t* before, size_t* after) {
  if (before) *before = 0;
  if (after) *after = 0;
  // 지난번 정리가 원래 파일을 지운 뒤 끊겼으면 임시 파일을 되살림
  if (!io.exists(path) && io.exists(tmp)) io.rename(tmp, path);

  size_t bytes = 0;
  if (record_size == 0 || buf == nullptr || buf_len == 0 || !io.openRead(path, &bytes))
    return CompactResult::kNotNeeded;
  const size_t n = bytes / record_size;  // 끝의 덜 쓴 조각은 버림
  if (before) *before = n;
  if (after) *after = n;
  if (n <= 2 * keep) {
    io.closeRead();
    return CompactResult::kNotNeeded;
  }
  if (!io.seekRead((n - keep) * record_size)) {
    io.closeRead();
    return CompactResult::kReadFail;
  }
  if (!io.openWrite(tmp)) {
    io.closeRead();
    return CompactResult::kWriteFail;
  }
  size_t left = keep * record_size;
  CompactResult res = CompactResult::kDone;
  while (left > 0) {
    const size_t want = left < buf_len ? left : buf_len;
    if (io.read(buf, want) != want) {
      res = CompactResult::kReadFail;
      break;
    }
    if (io.write(buf, want) != want) {
      res = CompactResult::kWriteFail;
      break;
    }
    left -= want;
  }
  io.closeRead();
  io.closeWrite();
  if (res != CompactResult::kDone) {
    io.remove(tmp);
    return res;
  }
  // 원래 파일 위로 이름 바꾸기 (LittleFS는 덮어씀). 안 되면 지우고 다시
  if (!io.rename(tmp, path)) {
    io.remove(path);
    if (!io.rename(tmp, path)) return CompactResult::kRenameFail;
  }
  if (after) *after = keep;
  return CompactResult::kDone;
}

}  // namespace hist
