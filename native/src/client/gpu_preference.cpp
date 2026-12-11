// PHASE 15+ (LANE P). ASK FOR THE FAST GPU.
//
// A laptop with two GPUs (an integrated chip driving the panel and a
// discrete card beside it -- NVIDIA Optimus, AMD switchable graphics) puts
// every program it doesn't recognise on the integrated chip to save power.
// The game was one of them: measured on the owner's laptop, the street at
// 1920x1080 ran on "Intel(R) Graphics" at about 10 fps while an RTX 5090
// sat idle. 60 fps minimum is not reachable from there by any amount of
// culling.
//
// Both drivers look for these two exported globals in the EXECUTABLE's own
// export table at process start and, finding them set, hand the process the
// discrete card. That's the documented contract (NVIDIA's "Enabling High
// Performance Graphics Rendering on Optimus Systems", AMD's PowerXpress
// note). They have to live in an object linked straight into granadad.exe
// -- a static library's unreferenced object would be dropped -- which is why
// this is its own file in the client target. A one-GPU machine ignores
// them. The player can still override it per app in Windows' graphics
// settings.
//
// Render-side only. The sim never sees which card draws it.

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001UL;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace granadad::client {

/// `--perf-log` only: the hold asks the scheduler for the front of the
/// queue, so a frame time measured while the machine is also compiling
/// (this one usually is) says what the GAME costs, not what the compiler
/// left it. A no-op off Windows. Never called on a played run.
void raisePerfPriority() noexcept {
#if defined(_WIN32)
    (void)SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    (void)SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
#endif
}

}  // namespace granadad::client
