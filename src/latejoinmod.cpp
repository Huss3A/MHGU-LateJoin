// Late Join for Switch emulators: a hub's quest can be joined after its host has departed. The logic is the recomp's own
// (runtime/hle/latejoin.c -> latejoin.inc, tools/from_recomp.py); here is what the recomp gives it: hooks, and messages to
// the other games. Those go as UDP broadcasts on a port of our own in the local play network, through the game's sockets,
// as the "Lag Compensation" plugin does.
#include "forge_ctors.h"
extern "C" {
#include "recomp_shim.h"
}
#define EXPORT extern "C" __attribute__((visibility("default"), used))
#define NAME "[LateJoin] "
#define PORT 47319            // (Lag Compensation: 47318)

struct Hook { void* target; void* detour; void* original; void* context; void** ctx_cell; bool has_ctx; };
extern "C" Hook forge_hook_create(void* target, void* detour, void** original);
extern "C" uint32_t forge_mem_getMainTextAddr(void);
struct PluginInitParam { uint16_t major, minor, patch; char name[64]; };

struct SockAddr { uint8_t len, family; uint16_t port; uint32_t ip, zero[2]; };  // port and ip: high byte first
extern "C" {
uint32_t _ZN2nn3ldn14GetIpv4AddressEPNS0_11Ipv4AddressEPNS0_10SubnetMaskE(uint32_t* ip, uint32_t* mask);  // 0: done
int _ZN2nn6socket6SocketEiii(int family, int type, int proto);
int _ZN2nn6socket10SetSockOptEiiiPKvj(int s, int level, int opt, const void* v, uint32_t n);
int _ZN2nn6socket5FcntlEiiz(int s, int cmd, ...);
int _ZN2nn6socket4BindEiPK8sockaddrj(int s, const SockAddr* a, uint32_t n);
int _ZN2nn6socket5CloseEi(int s);
int _ZN2nn6socket12GetLastErrnoEv(void);
int _ZN2nn6socket6SendToEiPKvjiPK8sockaddrj(int s, const void* d, uint32_t n, int flags, const SockAddr* a, uint32_t an);
int _ZN2nn6socket8RecvFromEiPvjiP8sockaddrPj(int s, void* d, uint32_t n, int flags, SockAddr* a, uint32_t* an);
uint32_t g_base;
}

namespace {
bool g_real, g_on, g_up;
uint32_t g_ip, g_bcast;
int g_sock = -1;

// ---- hooks: each detour hands its arguments over as registers, the form latejoin.c takes them in
constexpr int kHooks = 15;
typedef uint64_t (*Fn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
struct Slot { uint32_t fn; HostFn to; Fn orig; uint32_t high; bool seen; } g_h[kHooks];
int g_n;

template <int N> uint64_t Detour(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h) {
    if (!g_h[N].seen) g_h[N].seen = true, forge_log(0, NAME "hook %06X runs", RAW(g_h[N].fn));
    uint32_t stack[4] = {e, f, g, h};
    Cpu r = {};
    r.r[0] = a, r.r[1] = b, r.r[2] = c, r.r[3] = d, r.r[13] = (uint32_t)stack;
    g_h[N].to(&r);
    return (uint64_t)r.r[1] << 32 | r.r[0];
}
template <int... I> struct Seq {};
template <int N, int... I> struct Make : Make<N - 1, N - 1, I...> {};
template <int... I> struct Make<0, I...> { typedef Seq<I...> type; };
Fn g_detour[kHooks];
template <int... I> void Fill(Seq<I...>) { Fn d[] = {Detour<I>...}; for (int i = 0; i < kHooks; i++) g_detour[i] = d[i]; }

// Every function's first instruction in MHGU 1.4.0 (e51ff004: another plugin's hook, ours goes in front of it)
const uint32_t kFirst[kHooks][2] = {{0x5bdba0u, 0xe92d4bf0u}, {0x205d74u, 0xe92d4ff0u}, {0xdbabf4u, 0xe92d47f0u}, {0x4197b8u, 0xe92d41f0u}, {0x5c06b4u, 0xe92d4830u}, {0x5c0714u, 0xe92d4830u}, {0x5ad71cu, 0xe92d41f0u}, {0x3f4554u, 0xe92d41f0u}, {0x81171cu, 0xe92d4ff0u}, {0x75bc7cu, 0xe590005cu}, {0x866324u, 0xe92d4830u}, {0x3e1c04u, 0xe92d4ff0u}, {0x5a57e0u, 0xe92d4010u}, {0x5a9490u, 0xe92d4ff0u}, {0x3e29f4u, 0xe92d4070u}};
bool RightGame() {
    for (auto& f : kFirst) {
        uint32_t w = LD32(M(f[0]));
        if (w != f[1] && w != 0xE51FF004u) { forge_log(3, NAME "main+%X is %08X, not %08X: not MHGU 1.4.0. Off.", f[0] - 0x200000u, w, f[1]); return false; }
    }
    return true;
}

// ---- the network
bool Sane(uint32_t a) { return a >= 0x200000u && a < 0xF0000000u && !(a & 3); }
void CloseSock(const char* why) {
    if (g_sock >= 0) _ZN2nn6socket5CloseEi(g_sock), forge_log(1, NAME "%s", why);
    g_sock = -1, g_ip = 0, g_up = false;
}
uint16_t Port() { return (uint16_t)(PORT << 8 | PORT >> 8); }
void OpenSock(uint32_t ip, uint32_t mask) {
    int s = _ZN2nn6socket6SocketEiii(2, 2, 0);
    if (s < 0) { forge_log(2, NAME "socket: %d (errno %d)", s, _ZN2nn6socket12GetLastErrnoEv()); return; }
    int one = 1;
    _ZN2nn6socket10SetSockOptEiiiPKvj(s, 0xFFFF, 4, &one, 4);     // reuse the address
    _ZN2nn6socket10SetSockOptEiiiPKvj(s, 0xFFFF, 0x20, &one, 4);  // broadcast
    _ZN2nn6socket5FcntlEiiz(s, 4, 0x800);                         // don't wait
    SockAddr a = {16, 2, Port(), 0, {0, 0}};
    int r = _ZN2nn6socket4BindEiPK8sockaddrj(s, &a, sizeof a);
    if (r < 0) {
        forge_log(2, NAME "bind port %d: %d (errno %d)", PORT, r, _ZN2nn6socket12GetLastErrnoEv());
        _ZN2nn6socket5CloseEi(s);
        return;
    }
    g_sock = s, g_ip = ip, g_bcast = ip | ~mask, g_up = true;
    forge_log(1, NAME "link up: %d.%d.%d.%d, port %d", ip >> 24, ip >> 16 & 255, ip >> 8 & 255, ip & 255, PORT);
}
void Net() {
    static uint64_t next;
    uint32_t nw = LD32(M(0x01a843f0u)), hc = LD32(M(0x01a38d74u)), hall = Sane(hc) ? LD32(hc) : 0;
    // in a hub with a network: only then the game has local play started, which GetIpv4Address needs
    if (!Sane(nw) || !LD8(nw + 0x63e) || !Sane(hall) || !Sane(LD32(hall + 0xd84))) { CloseSock("link closed"); return; }
    uint64_t now = plat_now_ns();
    if (now >= next) {
        next = now + 1000000000ull;
        uint32_t ip = 0, mask = 0;
        if (_ZN2nn3ldn14GetIpv4AddressEPNS0_11Ipv4AddressEPNS0_10SubnetMaskE(&ip, &mask) || !ip) { CloseSock("link closed"); return; }
        if (ip != g_ip) { CloseSock("link closed: new address"); OpenSock(ip, mask); }
    }
    for (int i = 0; g_sock >= 0 && i < 32; i++) {
        uint32_t buf[64], n = sizeof(SockAddr);  // (more than our longest message, 128: they are told apart by their size, so none may be cut)
        SockAddr from = {};
        int got = _ZN2nn6socket8RecvFromEiPvjiP8sockaddrPj(g_sock, buf, sizeof buf, 0x80, &from, &n);  // 0x80: don't wait
        if (got < 1) break;
        latejoin_udp_received(__builtin_bswap32(from.ip), buf, (uint32_t)got);
    }
}
} // namespace

extern "C" {
void fnhook_set(uint32_t fn, HostFn to) {
    if (g_n >= kHooks) { forge_log(3, NAME "too many hooks"); return; }
    Slot& s = g_h[g_n];
    s.fn = fn, s.to = to;
    void* orig = nullptr;
    forge_hook_create((void*)fn, (void*)g_detour[g_n], &orig);
    s.orig = (Fn)orig;
    if (!orig) forge_log(3, NAME "hook %06X failed", RAW(fn));
    g_n++;
}
void fnhook_call_original(Cpu* c, uint32_t fn) {
    for (int i = 0; i < g_n; i++) {
        if (g_h[i].fn != fn) continue;
        const uint32_t* t = (const uint32_t*)c->r[13];
        uint64_t r = g_h[i].orig(c->r[0], c->r[1], c->r[2], c->r[3], t[0], t[1], t[2], t[3]);
        c->r[0] = (uint32_t)r, c->r[1] = (uint32_t)(r >> 32);
        return;
    }
}
uint32_t hle_alloc(uint32_t size) {
    static uint64_t pool[80];
    static uint32_t used;
    uint32_t at = used;
    used += (size + 7) / 8;
    return (uint32_t)&pool[at];
}
bool ldn_net_up(void) { return g_up; }
uint32_t ldn_own_ip(void) { return g_ip; }
void ldn_send_aux(const void* data, uint32_t len) {
    if (g_sock < 0) return;
    SockAddr a = {16, 2, Port(), __builtin_bswap32(g_bcast), {0, 0}};
    int r = _ZN2nn6socket6SendToEiPKvjiPK8sockaddrj(g_sock, data, len, 0, &a, sizeof a);
    static bool told;
    if (r < 0 && !told) told = true, forge_log(2, NAME "send: %d (errno %d)", r, _ZN2nn6socket12GetLastErrnoEv());
}
// The game's own language, where we have it: 7 Traditional and 8 Simplified Chinese (sGameControl +0xa5)
int game_text_language(void) {
    uint32_t g = LD32(M(0x01a8ca48u)), l = Sane(g) ? LD8(g + 0xa5) : 0;
    return l == 7 || l == 8;
}
const char* settings_text(int lang, const char* text) {
    if (!lang) return text;
    return text[11] == 'O' ? "\u4e2d\u9014\u52a0\u5165\uff1a\u53ef\u4ee5" : "\u4e2d\u9014\u52a0\u5165\uff1a\u4e0d\u53ef";
}
void copy_text(char* to, uint32_t size, const char* s) {
    uint32_t i = 0;
    for (; s[i] && i + 1 < size; i++) to[i] = s[i];
    to[i] = 0;
}
}

EXPORT void forge_onLoad(PluginInitParam* p) {
    g_real = fc_runCtors();
    p->major = 1, p->minor = 1, p->patch = 1;  // (manifest.json has it too)
    copy_text(p->name, sizeof p->name, "Late Join");
    g_base = forge_mem_getMainTextAddr();
}
EXPORT void forge_onInit() {
#ifndef LJ_ANY_HOST
    if (!g_real) { forge_log(1, NAME "this is the PC port: not started (the plugin is for emulators)"); return; }
#endif
    if (!RightGame()) return;
    Fill(Make<kHooks>::type());
    latejoin_init();
    g_on = g_n == kHooks;
    for (int i = 0; i < g_n; i++) g_on &= g_h[i].orig != nullptr;
    forge_log(1, NAME "ready, %d hooks, port %d%s", g_n, PORT, g_on ? "" : ": NOT all went in, off");
}
EXPORT void forge_onUpdate(float) {
    if (!g_on) return;
    Net();
    Cpu c = {};
    latejoin_tick(&c);
}
