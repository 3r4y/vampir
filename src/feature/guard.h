#ifndef VAMPIR_FEATURE_GUARD_H_
#define VAMPIR_FEATURE_GUARD_H_

namespace feature {

// Runs `body` under SEH, false when it faulted. SEH needs its own frame, so
// the body is a plain function pointer rather than a callable with locals.
bool Guard(void (*body)());

}  // namespace feature

#endif  // VAMPIR_FEATURE_GUARD_H_
