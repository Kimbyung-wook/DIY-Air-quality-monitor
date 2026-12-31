#include "app/parts.h"

namespace app {

namespace {
Parts* g_parts = nullptr;
}  // namespace

void setParts(Parts* p) { g_parts = p; }
Parts& parts() { return *g_parts; }

}  // namespace app
