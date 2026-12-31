// st_mode_glue.h 설명
#include "app/st_mode_glue.h"

#include "app/st_mode_ctl.h"

namespace app {

namespace {
st_mode::Status g_status;
}  // namespace

const st_mode::Status& stStatus() { return g_status; }
void stSetStatus(const st_mode::Status& s) { g_status = s; }

}  // namespace app
