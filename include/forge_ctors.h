// forge_ctors.h - run a plugin's static constructors on hosts that don't.
// MHGURecomp runs DT_INIT_ARRAY before forge_onLoad; real Forge (Switch emulators) never runs it, so every global with
// a run-time initialiser stays zero (seen: KatSmithy crashed on a null entry of a string table).
// Use: include ONCE (in one .cpp, outside any namespace) and call fc_runCtors() as the first line of forge_onLoad.
// It does nothing where the host already ran them. Needs __init_array_start__/__init_array_end__ from plugin.ld.
#pragma once

extern "C" {
typedef void (*fc_ctor_fn)(void);
extern fc_ctor_fn __init_array_start__[] __attribute__((visibility("hidden")));
extern fc_ctor_fn __init_array_end__[] __attribute__((visibility("hidden")));
}

static volatile unsigned int fc_ctorsRan;
__attribute__((constructor(101))) static void fc_ctorMark() { fc_ctorsRan = 1; }

// true when this call ran them (real Forge), false when the host already had.
static inline bool fc_runCtors() {
    if (fc_ctorsRan) return false;
    for (fc_ctor_fn* p = __init_array_start__; p < __init_array_end__; ++p)
        if (*p && *p != reinterpret_cast<fc_ctor_fn>(-1)) (*p)();
    return true;
}
