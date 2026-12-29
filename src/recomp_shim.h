// What the recomp gives latejoin.c, made from Forge and the game's own functions.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "forge_compat.h"

extern uint32_t g_base;                              // the game's program in memory (the recomp's numbers have it at 0x200000)
#define M(a) ((uint32_t)(a) - 0x200000u + g_base)
#define RAW(a) ((uint32_t)(a) - g_base + 0x200000u)

typedef struct Cpu { uint32_t r[16]; } Cpu;          // a hooked function's arguments: r0-r3, [r13] the ones on the stack; r0 the result
typedef void (*HostFn)(Cpu *c);
#define RET(v) (c->r[0] = (uint32_t)(v))
#define LD8(a) (*(volatile uint8_t *)(a))
#define LD16(a) (*(volatile uint16_t *)(a))
#define LD32(a) (*(volatile uint32_t *)(a))
#define ST8(a, v) (*(volatile uint8_t *)(a) = (uint8_t)(v))
#define ST16(a, v) (*(volatile uint16_t *)(a) = (uint16_t)(v))
#define ST32(a, v) (*(volatile uint32_t *)(a) = (uint32_t)(v))
#define G2H(a) ((void *)(a))
#define LOG(...) forge_log(1, __VA_ARGS__)

void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);

static inline uint32_t game_call(uint32_t fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4) {
    return ((uint32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))fn)(a0, a1, a2, a3, a4, 0, 0, 0);
}
void fnhook_set(uint32_t fn, HostFn to);
void fnhook_call_original(Cpu *c, uint32_t fn);
#define hle_register(name, fn) (fn)
uint32_t hle_alloc(uint32_t size);                   // kept until the game closes

static inline uint64_t plat_now_ns(void) { return fc_tick() * 625 / 12; }  // (19.2 MHz)
bool ldn_net_up(void);                               // we are in a hub with a network (looked up once a frame)
void ldn_send_aux(const void *data, uint32_t len);   // to every other game in it
uint32_t ldn_own_ip(void);                           // ours in the local play network, 0: none
#define ldn_crossplay() true                         // (always as the recomp in crossplay: UDP broadcasts)
#define config_live_late_join() true
#define UI_TEXT(s) s
int game_text_language(void);
const char *settings_text(int lang, const char *text);
void copy_text(char *to, uint32_t size, const char *s);
#define snprintf(to, size, format, s) copy_text(to, size, s)

// (all of it runs on the game's thread, the packets are read there too)
typedef int pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER 0
#define pthread_mutex_lock(m) ((void)(m))
#define pthread_mutex_unlock(m) ((void)(m))

void latejoin_init(void);
void latejoin_tick(Cpu *c);
void latejoin_udp_received(uint32_t src_ip, const void *data, uint32_t len);
