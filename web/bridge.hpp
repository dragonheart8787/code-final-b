// C interface between a front end and the existing C++ engine. It only forwards
// calls: no simulation, dispatch or statistics logic lives here.
//
// The same file is compiled to WebAssembly (the web page) and natively (the
// consistency replay tool). Returned strings stay valid until the next call.
#pragma once

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define EL_EXPORT extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define EL_EXPORT extern "C"
#endif

// mode 0 = Classic (assignment configuration; the other choices are ignored),
// mode 1 = Advanced. Returns 1 on success, 0 with el_error() otherwise.
EL_EXPORT int el_new(int mode, const char* algorithm, const char* scenario, const char* rule,
                     const char* seed);
EL_EXPORT const char* el_error();

// Same keys as the terminal version (save, load, export and quit excluded).
EL_EXPORT void el_key(int key);
EL_EXPORT void el_advance(double seconds);  // display pacing: runs the ticks due
EL_EXPORT void el_steps(int count);         // `count` single steps (pauses)
EL_EXPORT int el_choose_algorithm(const char* key);
EL_EXPORT int el_choose_scenario(const char* key);
EL_EXPORT int el_toggle_elevator(int car);  // fail or recover

EL_EXPORT const char* el_state();    // JSON snapshot for drawing
EL_EXPORT const char* el_options();  // JSON lists for the controls
EL_EXPORT const char* el_hash();     // Simulation::stateHash as decimal text
EL_EXPORT const char* el_save();     // desktop save file format; "" on failure
EL_EXPORT int el_load(const char* text);
