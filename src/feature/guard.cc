#include "feature/guard.h"

#include <windows.h>

namespace feature {

bool Guard(void (*body)()) {
  __try {
    body();
    return true;
  } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                               : EXCEPTION_CONTINUE_SEARCH) {
    return false;
  }
}

}  // namespace feature
