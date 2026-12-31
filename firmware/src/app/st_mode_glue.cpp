// st_mode_glue.h 설명
#include "app/st_mode_glue.h"

#include "app/st_mode_ctl.h"
#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
#include "st/st_direct.h"
#endif

namespace app {

namespace {
st_mode::Status g_status;
}  // namespace

const st_mode::Status& stStatus() { return g_status; }
st_mode::Run stRun() {
#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
  return st_direct::run();
#else
  return st_mode::Run::NotStarted;
#endif
}
void stSetStatus(const st_mode::Status& s) { g_status = s; }

}  // namespace app
