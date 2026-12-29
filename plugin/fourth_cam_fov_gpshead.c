// Fourth Cam VI-Muse — dynamic vehicle first-person FOV (native VISE plugin)
//
// Independent implementation (VISE only). The VODKA native first_person_fov
// lens only drives VODKA's own F7 camera slot, not the game's native
// first-person camera our View-button cycle activates, so this plugin hooks
// the game image's final per-frame camera publish call instead:
//
//   lea rcx, [rsp+0x1d0]        ; camFrame on the stack
//   call publish_frame          ; FOV (vertical degrees) at [rcx+0x50]
//
// The call site is located by a unique byte pattern in the game image
// (.text), verified against build 1.0.2.1; if the pattern is absent or
// ambiguous the plugin refuses to patch anything. A small trampoline
// replaces the frame FOV with our curve value only while the tick gates
// say the player is seated as driver in first person (no aim/pause/
// loading); otherwise it is a pure pass-through to the original publisher,
// so stock FOV is untouched outside vehicle first person. The original
// call displacement is restored on shutdown.
//
// Curve (horizontal degrees at 16:9): base 90 in vehicle FP, opens hard
// with strong acceleration (head thrown back, up to +20) plus speed (up
// to +10 at 250 km/h), ceiling 120 only with very high speed AND strong
// acceleration together. Braking closes it aggressively: fast attack
// (~170 ms, abrupt hard brake is not smoothed away), down to floor 70
// under hard braking (~-6 m/s^2). Opening stays ~600 ms critically
// damped, but recovering back up to the 90 base after braking is faster
// (~300 ms) so the angle does not linger closed. The frame stores vertical
// degrees, converted as V = 2*atan(tan(H/2) * 9/16).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "vise.h"

#define VIEW(s) (vise_str_view_t){s, sizeof(s)-1}
#define VERSION_STRING "2.4.0"

typedef struct { uint64_t a, b; } Entity;
static bool exists(Entity x) { return x.a || x.b; }
static bool equal(Entity x, Entity y) { return x.a == y.a && x.b == y.b; }

static const vise_host_api_v1 *host;
static vise_handle_t handle;
static HANDLE instance;

static void log_line(vise_log_level_t level, const char *format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    host->log(host->ctx, level, (vise_str_view_t){text, strlen(text)});
}

// Only the public VISE 1.5 ABI. Each entity occupies TWO 64-bit slots.
// Hashes pinned to profiles/natives.1.0.2.1.json.
static bool invoke(uint64_t hash, unsigned count, const uint64_t *args, unsigned slots, void *out)
{
    vise_native_ctx_v1 c = {.size=sizeof c, .arg_count=count};
    if (count) memcpy(c.args, args, count * sizeof(*args));
    if (host->invoke_native(host->ctx, hash, &c) != VISE_OK ||
        c.return_count < slots || c.return_count > VISE_NATIVE_MAX_RETURNS) return false;
    if (slots) memcpy(out, c.returns, slots * sizeof(uint64_t));
    return true;
}

static int scalar(uint64_t hash, unsigned count, const uint64_t *args)
{
    uint64_t value;
    return invoke(hash, count, args, 1, &value) ? (int)value : -1;
}

// ---- Frame FOV hook ----
// Shared with the trampoline: enabled byte at +0, target vertical FOV
// (float degrees) at +4. Written by tick, read on the game thread.
typedef struct {
    volatile uint8_t enabled;
    uint8_t pad[3];
    volatile float target_vertical;
    volatile float yaw_deg;        // smoothed head yaw, + = left (config sign)
    volatile float center_deg;     // centralizacao: yaw aplicado a matriz do frame
    volatile int quat_offset;      // byte offset of quaternion in camFrame, -1 = unknown/off
    volatile int quat_w_first;     // 1 if w,x,y,z ; 0 if x,y,z,w
    volatile float yaw_sign;
    volatile int capture_request;  // 1 = copy frame floats for layout diagnosis
    volatile int captured;
    float capture_buf[32];
} HookState;
static HookState hook_state;

// Runs on the game thread from the trampoline, before the publisher.
// Writes FOV (proven) and, ONLY if quat_offset was configured after the
// frame layout is proven on the real game, composes a small yaw around
// world Z (GTA up) into the frame quaternion: q' = q_yaw * q.
// A norm check refuses to touch anything that is not a unit quaternion.
static void apply_frame(float *frame)
{
    if (hook_state.capture_request && !hook_state.captured) {
        memcpy(hook_state.capture_buf, frame, sizeof hook_state.capture_buf);
        hook_state.captured = 1;
        hook_state.capture_request = 0;
    }
    if (!hook_state.enabled) return;
    frame[0x50 / 4] = hook_state.target_vertical;
    // Centralizacao (provado 2026-12-28): frame comeca com matriz de
    // eixos da camera (3 vec4: direita, frente, cima) + posicao.
    // Rotacionar x,y dos 3 eixos em torno de Z gira a vista no mundo.
    double cyaw = hook_state.center_deg;
    if (fabs(cyaw) > 0.01 && fabs(cyaw) < 180.0) {
        double a = cyaw * 0.017453292519943295;
        double c = cos(a), sn = sin(a);
        for (int row = 0; row < 3; row++) {
            float *v = frame + row * 4;
            double x = v[0], y = v[1];
            double n = sqrt(x*x + y*y + (double)v[2]*v[2]);
            if (!(n > 0.9 && n < 1.1)) continue;
            v[0] = (float)(c * x - sn * y);
            v[1] = (float)(sn * x + c * y);
        }
    }
    int off = hook_state.quat_offset;
    double yaw = hook_state.yaw_deg * hook_state.yaw_sign;
    if (off < 0 || off > 0x70 || (off & 3) || fabs(yaw) < 0.01) return;
    float *q = (float *)((char *)frame + off);
    double x, y, z, w;
    if (hook_state.quat_w_first) { w=q[0]; x=q[1]; y=q[2]; z=q[3]; }
    else { x=q[0]; y=q[1]; z=q[2]; w=q[3]; }
    double n = sqrt(x*x + y*y + z*z + w*w);
    if (!(n > 0.9 && n < 1.1)) return;
    double half = yaw * 0.008726646259971648; // deg -> rad/2
    double s = sin(half), c = cos(half);
    // q_yaw = (0,0,s,c); q' = q_yaw * q
    double nx = c*x - s*y, ny = c*y + s*x, nz = c*z + s*w, nw = c*w - s*z;
    if (hook_state.quat_w_first) { q[0]=(float)nw; q[1]=(float)nx; q[2]=(float)ny; q[3]=(float)nz; }
    else { q[0]=(float)nx; q[1]=(float)ny; q[2]=(float)nz; q[3]=(float)nw; }
}

static BYTE *call_site;          // address of the call instruction in game image
static int32_t orig_disp;        // original rel32 displacement
static BYTE *trampoline;         // allocated, intentionally leaked on shutdown
static bool hook_installed;

// Pattern (build 1.0.2.1, verified unique in .text):
//   vmovss xmm0, [rdi+0x5c]              c5 fa 10 47 5c
//   vucomiss xmm0, [rip+disp32]          c5 f8 2e 05 xx xx xx xx
//   jb +0xe3                             0f 82 e3 00 00 00
//   lea rcx, [rsp+0x1d0]                 48 8d 8c 24 d0 01 00 00
//   call publish                         e8 xx xx xx xx
// Publisher prologue: push rsi; push rdi; sub rsp, 0xf8
//                      56 57 48 81 ec f8 00 00 00
static BYTE *find_publish_call(BYTE *image, DWORD size)
{
    IMAGE_NT_HEADERS *nt = (void *)(image + ((IMAGE_DOS_HEADER *)image)->e_lfanew);
    IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
    BYTE *found = NULL;
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (memcmp(section->Name, ".text", 6)) continue;
        DWORD start = section->VirtualAddress, length = section->Misc.VirtualSize;
        if (start >= size || length > size - start || length < 32) return NULL;
        BYTE *code = image + start;
        for (DWORD j = 0; j + 32 <= length; ++j) {
            BYTE *p = code + j;
            if (memcmp(p, "\xc5\xfa\x10\x47\x5c\xc5\xf8\x2e\x05", 9)) continue;
            if (memcmp(p + 13, "\x0f\x82\xe3\x00\x00\x00", 6)) continue;
            if (memcmp(p + 19, "\x48\x8d\x8c\x24\xd0\x01\x00\x00\xe8", 9)) continue;
            BYTE *call = p + 27;
            int32_t disp;
            memcpy(&disp, call + 1, 4);
            BYTE *target = call + 5 + disp;
            if (target < image || target + 9 > image + size) continue;
            if (memcmp(target, "\x56\x57\x48\x81\xec\xf8\x00\x00\x00", 9)) continue;
            if (found) return NULL; // ambiguous: refuse
            found = call;
        }
    }
    return found;
}

static bool write_call_disp(BYTE *call, int32_t disp)
{
    DWORD old, ignored;
    if (!VirtualProtect(call, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(call + 1, &disp, 4);
    bool ok = VirtualProtect(call, 5, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
    return ok;
}

static bool hook_install(BYTE *image, DWORD size)
{
    call_site = find_publish_call(image, size);
    if (!call_site) return false;
    memcpy(&orig_disp, call_site + 1, 4);
    BYTE *publisher = call_site + 5 + orig_disp;

    // Trampoline must be within rel32 reach of the call site.
    trampoline = NULL;
    for (int64_t delta = 0; delta < (int64_t)0x70000000 && !trampoline; delta += 0x1000000) {
        trampoline = VirtualAlloc(image + size + delta, 256,
                                  MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!trampoline && delta)
            trampoline = VirtualAlloc(image - 0x1000000 - delta, 256,
                                      MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    }
    if (!trampoline) return false;
    int64_t reach = (trampoline - (call_site + 5));
    if (reach < INT32_MIN || reach > INT32_MAX) return false;

    // push rax rcx rdx r8 r9 r10 r11; sub rsp,0x20
    // mov rax,&apply_frame; call rax   (rcx = camFrame, unchanged)
    // add rsp,0x20; pop r11 r10 r9 r8 rdx rcx rax
    // jmp qword ptr [rip+0]; dq publisher
    BYTE code[96];
    size_t n = 0;
    const BYTE pushes[] = {0x50,0x51,0x52,0x41,0x50,0x41,0x51,0x41,0x52,0x41,0x53};
    memcpy(code+n, pushes, sizeof pushes); n += sizeof pushes;
    code[n++]=0x48; code[n++]=0x83; code[n++]=0xEC; code[n++]=0x20; // sub rsp,0x20
    code[n++]=0x48; code[n++]=0xB8;                                 // mov rax,imm64
    uint64_t apply_addr = (uint64_t)(uintptr_t)&apply_frame;
    memcpy(code+n,&apply_addr,8); n+=8;
    code[n++]=0xFF; code[n++]=0xD0;                                 // call rax
    code[n++]=0x48; code[n++]=0x83; code[n++]=0xC4; code[n++]=0x20; // add rsp,0x20
    const BYTE pops[] = {0x41,0x5B,0x41,0x5A,0x41,0x59,0x41,0x58,0x5A,0x59,0x58};
    memcpy(code+n, pops, sizeof pops); n += sizeof pops;
    code[n++] = 0xFF; code[n++] = 0x25;                 // jmp [rip+0]
    memset(code + n, 0, 4); n += 4;
    uint64_t pub_addr = (uint64_t)(uintptr_t)publisher;
    memcpy(code + n, &pub_addr, 8); n += 8;
        memcpy(trampoline, code, n);
    FlushInstructionCache(GetCurrentProcess(), trampoline, n);

    hook_state.enabled = 0;
    hook_state.target_vertical = 43.0f;
    hook_state.yaw_deg = 0;
    hook_state.quat_offset = -1;   // OFF until frame layout is proven
    hook_state.quat_w_first = 0;
    hook_state.yaw_sign = 1.0f;
    hook_state.capture_request = 0;
    hook_state.captured = 0;
    if (!write_call_disp(call_site, (int32_t)reach)) return false;
    hook_installed = true;
    log_line(VISE_LOG_INFO, "FourthCam: frame FOV hook at image+0x%llx publisher+0x%llx",
             (unsigned long long)(call_site - image),
             (unsigned long long)(publisher - image));
    return true;
}

static void hook_remove(void)
{
    hook_state.enabled = 0;
    if (hook_installed && call_site) write_call_disp(call_site, orig_disp);
    hook_installed = false;
    // Trampoline intentionally not freed: a game thread may still be in it.
}

// ---- Curve ----
typedef struct {
    double angle;   // current horizontal degrees
    double rate;
    double accel;
    double prev_speed;
    bool have_prev;
    bool active;
    Entity vehicle;
} Curve;
static Curve curve;
static int diag_last_state = -1;
static double diag_timer;

static double horizontal_to_vertical(double h)
{
    const double half_deg = 0.008726646259971648; // pi/360
    return 2.0 * atan(tan(h * half_deg) * (9.0 / 16.0)) / (2.0 * half_deg);
}

static void curve_release(void)
{
    hook_state.enabled = 0;
    hook_state.yaw_deg = 0;
    curve.active = false;
    curve.have_prev = false;
    curve.accel = 0;
    curve.rate = 0;
}

static void curve_update(Entity vehicle, float speed, double dt)
{
    if (!isfinite(speed) || speed < 0 || !(dt > 0)) { curve_release(); return; }
    if (!curve.active || !equal(vehicle, curve.vehicle)) {
        curve.active = true;
        curve.vehicle = vehicle;
        curve.angle = 90.0;
        curve.rate = 0;
        curve.accel = 0;
        curve.have_prev = false;
    }
    if (curve.have_prev) {
        double raw = (speed - curve.prev_speed) / dt;
        raw = fmax(-12.0, fmin(12.0, raw));
        // Braking registers fast; acceleration builds slower. Recovering
        // from a negative (braking) estimate is fast too, so the target
        // returns to base promptly once the brake is released.
        double blend = raw < curve.accel ? dt * 14.0
                     : curve.accel < 0 ? dt * 10.0 : dt * 4.0;
        curve.accel += (raw - curve.accel) * fmin(1.0, blend);
    }
    curve.prev_speed = speed;
    curve.have_prev = true;

    double kmh = speed * 3.6;
    double speed_part = 10.0 * fmin(kmh / 250.0, 1.0);
    double accel_part;
    if (curve.accel >= 0)
        accel_part = fmin(20.0, curve.accel * 2.2);
    else if (curve.accel >= -3.0)
        accel_part = curve.accel * 2.0;
    else
        accel_part = fmax(-20.0, -6.0 + (curve.accel + 3.0) * 4.5);
    double target = fmax(70.0, fmin(120.0, 90.0 + speed_part + accel_part));
    // Anti-jump clamp, but hard braking may plunge fast and recovery
    // from below base may climb back faster than normal opening.
    double drop = curve.accel < -3.0 ? 12.0 : 2.5;
    double rise = curve.angle < 90.0 ? 8.0 : 2.5;
    target = fmax(curve.angle - drop, fmin(curve.angle + rise, target));
    double step_dt = fmin(dt, .05);
    // Asymmetric smoothing: braking attack ~170 ms, recovery from below
    // base back toward 90 ~300 ms, opening above base ~600 ms.
    double omega = (target < curve.angle && curve.accel < 0)
        ? 1925.0 / 170.0
        : (curve.angle < 90.0 && target > curve.angle)
        ? 1925.0 / 300.0 : 1925.0 / 600.0;
    double error = curve.angle - target;
    double step = (curve.rate + omega * error) * step_dt;
    double decay = exp(-omega * step_dt);
    curve.rate = (curve.rate - omega * step) * decay;
    curve.angle = fmax(70.0, fmin(120.0, target + (error + step) * decay));
    if (fabs(curve.angle - target) < .00001 && fabs(curve.rate) < .0001) {
        curve.angle = target;
        curve.rate = 0;
    }
    hook_state.target_vertical = (float)horizontal_to_vertical(curve.angle);
    hook_state.enabled = 1;
}

// ---- Observation via VISE natives ----
#define FIRST_PERSON_ACTIVE 0xE391F2AC5DB3E2CBULL

static double head_yaw; static int head_indicator, gps_side, head_mode; static double gps_dist = 1e9, gps_deg;
static int center_was_active; static double center_settle; static int center_done; static double center_inactive;
static void head_update(Entity vehicle, double dt);
static void diag_log(int state, const char *reason, int pause, int loading,
                     int gameplay, int first, int aim, int inside, int entering,
                     int seated, int driver_ok, float speed, double dt)
{
    diag_timer += dt > 0 ? dt : 0;
    bool changed = state != diag_last_state;
    if (!changed && diag_timer < 1.0) return;
    diag_timer = 0;
    diag_last_state = state;
    log_line(VISE_LOG_INFO,
        "FourthCam diag state=%d reason=%s pause=%d loading=%d gameplay=%d fp=%d aim=%d "
        "inside=%d entering=%d seated=%d driver=%d speed=%.2f accel=%.2f angle_h=%.2f "
        "target_v=%.2f enabled=%d hook=%d dt=%.4f head_yaw=%.1f mode=%d ind=%d gps_side=%d gps_dist=%.0f gps_deg=%.0f quat_off=%d",
        state, reason, pause, loading, gameplay, first, aim, inside, entering,
        seated, driver_ok, (double)speed, curve.accel, curve.angle,
        (double)hook_state.target_vertical, (int)hook_state.enabled,
        (int)hook_installed, dt, head_yaw, head_mode, head_indicator, gps_side, gps_dist > 1e8 ? -1 : gps_dist, gps_deg, (int)hook_state.quat_offset);
}

static void VISE_CALL tick(void *user, double dt)
{
    (void)user;
    int pause = scalar(0x720E1FEEB8C2F549ULL,0,NULL);     // _GET_PAUSE_STATE_FLAGS
    int loading = scalar(0x6F9A64F38E2B40A7ULL,0,NULL);   // GET_IS_LOADING_SCREEN_ACTIVE
    int gameplay = scalar(0xB7CB1BED799F158EULL,0,NULL);  // IS_GAMEPLAY_CAM_RENDERING
    int first = scalar(FIRST_PERSON_ACTIVE,0,NULL);
    int aim = scalar(0x46F61F889670BA90ULL,0,NULL);       // IS_AIM_CAM_ACTIVE
    int inside = -9, entering = -9, seated = -9, driver_ok = -9;
    float speed = NAN;
    if (!hook_installed) {
        center_inactive += dt; if (center_inactive > 0.5) { center_was_active = 0; center_done = 0; hook_state.center_deg = 0; }
        diag_log(0, "no-hook", pause, loading, gameplay, first, aim, inside, entering, seated, driver_ok, speed, dt);
        curve_release(); return;
    }
    if (pause != 0 || loading != 0 || gameplay != 1 || first != 1 || aim != 0) {
        center_inactive += dt; if (center_inactive > 0.5) { center_was_active = 0; center_done = 0; hook_state.center_deg = 0; }
        diag_log(1, "gate-basic", pause, loading, gameplay, first, aim, inside, entering, seated, driver_ok, speed, dt);
        curve_release();
        return;
    }
    Entity ped, vehicle, driver;
    if (!invoke(0x6471F11FF69D8A77ULL,0,NULL,2,&ped) || !exists(ped)) {
        center_inactive += dt; if (center_inactive > 0.5) { center_was_active = 0; center_done = 0; hook_state.center_deg = 0; }
        diag_log(2, "no-ped", pause, loading, gameplay, first, aim, inside, entering, seated, driver_ok, speed, dt);
        curve_release(); return;
    }
    uint64_t ped_args[] = {ped.a, ped.b, 0, 0, 0};
    inside = scalar(0xE2DA35F466854298ULL,5,ped_args);    // IS_PED_IN_ANY_VEHICLE
    entering = scalar(0xA8DDB87144F9D4D4ULL,2,ped_args);  // IS_PED_GETTING_INTO_A_VEHICLE
    seated = scalar(0x124601077D955A79ULL,2,ped_args);    // IS_PED_SITTING_IN_ANY_VEHICLE
    if (inside != 1 || entering != 0 || seated != 1) {
        center_inactive += dt; if (center_inactive > 0.5) { center_was_active = 0; center_done = 0; hook_state.center_deg = 0; }
        diag_log(3, "gate-seated", pause, loading, gameplay, first, aim, inside, entering, seated, driver_ok, speed, dt);
        curve_release();
        return;
    }
    if (!invoke(0xE5D157829F6B52FEULL,3,ped_args,2,&vehicle) || !exists(vehicle)) {
        center_inactive += dt; if (center_inactive > 0.5) { center_was_active = 0; center_done = 0; hook_state.center_deg = 0; }
        diag_log(4, "no-vehicle", pause, loading, gameplay, first, aim, inside, entering, seated, driver_ok, speed, dt);
        curve_release();
        return;
    }
    uint64_t veh_args[] = {vehicle.a, vehicle.b, UINT64_MAX};
    driver_ok = invoke(0x8F49AC9944BF22DDULL,3,veh_args,2,&driver) && equal(ped, driver) ? 1 : 0;
    if (!driver_ok) {
        center_inactive += dt; if (center_inactive > 0.5) { center_was_active = 0; center_done = 0; hook_state.center_deg = 0; }
        diag_log(5, "not-driver", pause, loading, gameplay, first, aim, inside, entering, seated, driver_ok, speed, dt);
        curve_release();
        return;
    }
    uint64_t speed_bits;
    if (invoke(0x5ACC207E04945AEFULL,2,veh_args,1,&speed_bits))
        memcpy(&speed, &speed_bits, sizeof(float));          // GET_ENTITY_SPEED
    // Centralizacao interna (2026-12-28): Luau do VISE nao tem io, entao
    // o plugin le o heading relativo e aplica o giro contrario no frame.
    // Dispara ao ficar ativo (sentou em FP ou trocou pra FP ja sentado).
    center_inactive = 0;
    if (!center_was_active) {
        center_was_active = 1; center_done = 0; center_settle = 0;
        hook_state.center_deg = 0;
    }
    if (!center_done) {
        center_settle += dt;
        // Nascer no marco 0: le uma vez no primeiro frame ativo e trava.
        // (Seguir corrigindo causava flickadas: relHdg pula na animacao.)
        if (center_settle >= 0.0) {
            uint64_t rel_bits;
            if (invoke(0xFB7667553B540AC9ULL,0,NULL,1,&rel_bits)) {
                float rel_rad; memcpy(&rel_rad, &rel_bits, sizeof(float));
                double rel_deg = rel_rad * 57.29577951308232;
                if (fabs(rel_deg) > 12.0 && fabs(rel_deg) < 180.0)
                    hook_state.center_deg = (float)(-rel_deg);
                log_line(VISE_LOG_INFO,
                        "FourthCam center rel_deg=%.1f center_deg=%.1f",
                        rel_deg, (double)hook_state.center_deg);
            }
            center_done = 1;
        }
    }
    curve_update(vehicle, speed, dt);
    head_update(vehicle, dt);
    diag_log(6, "active", pause, loading, gameplay, first, aim,
             inside, entering, seated, driver_ok, speed, dt);
}


// ---- GPS head (EXPERIMENTAL, not tested in game) ----
// Route layout facts (GPS manager RVA, slot stride, node arrays, junction
// flag) follow the public AutoIndicators plugin by LoronsoDev (MIT),
// https://github.com/LoronsoDev/gta6-vise-mods - reimplemented here.
// That mod only WRITES the indicator via
// VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS (0x1561A233A564614A); no getter
// is known, so indicator state comes from the companion Luau script
// tracking D-pad taps, via a small command file:
//   indicator=<0 none|1 left|2 right> stick=<right stick x> seq=<n>
// Head rule (Jonata): yaw only when indicator side == GPS maneuver side
// AND distance to junction <= 15 m; target clamp +-25 deg, ~600 ms
// smoothing; right-stick input suppresses it (player always wins).
#define GPS_MANAGER_RVA 0x7BC7E88ULL
static BYTE *game_image;
static double head_rate, head_poll, head_suppress;
static double head_stick;

static bool mem_read(uintptr_t a, void *out, size_t n)
{
    // Guarded by VirtualQuery: only committed readable pages.
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery((void *)a, &mbi, sizeof mbi)) return false;
    if (mbi.State != MEM_COMMIT) return false;
    DWORD p = mbi.Protect & 0xFF;
    if (p == PAGE_NOACCESS || p == PAGE_EXECUTE) return false;
    if ((uintptr_t)mbi.BaseAddress + mbi.RegionSize < a + n) return false;
    memcpy(out, (void *)a, n);
    return true;
}
static bool mem_u64(uintptr_t a, uint64_t *o) { return mem_read(a, o, 8); }

static void head_read_command(void)
{
    char path[MAX_PATH];
    const char *local = getenv("LOCALAPPDATA");
    FILE *f = NULL;
    if (local) {
        snprintf(path, sizeof path, "%s\\VODKA\\scripts\\.data\\fourth_cam_head.txt", local);
        f = fopen(path, "r");
    }
    if (!f) f = fopen("scripts\\.data\\fourth_cam_head.txt", "r");
    if (!f) return;
    char buf[256] = {0};
    if (fread(buf, 1, sizeof buf - 1, f)) {
        int ind; double stick;
        int mode = 0;
        double center = 0;
        if (sscanf(buf, "indicator=%d stick=%lf mode=%d center=%lf",
                   &ind, &stick, &mode, &center) >= 2) {
            head_indicator = ind; head_stick = stick; head_mode = mode;
            hook_state.center_deg = (float)center;
        }
    }
    fclose(f);
    // Optional config: quat_offset etc, only after layout is proven.
    if (local) {
        snprintf(path, sizeof path, "%s\\VODKA\\plugins\\FourthCamHead.ini", local);
        f = fopen(path, "r");
        if (f) {
            char line[128];
            while (fgets(line, sizeof line, f)) {
                int v; double d;
                if (sscanf(line, "quat_offset=%d", &v) == 1) hook_state.quat_offset = v;
                else if (sscanf(line, "quat_w_first=%d", &v) == 1) hook_state.quat_w_first = v;
                else if (sscanf(line, "yaw_sign=%lf", &d) == 1) hook_state.yaw_sign = (float)d;
                else if (strncmp(line, "mode=agressivo", 14) == 0) head_mode = 1;
                else if (strncmp(line, "mode=suave", 10) == 0) head_mode = 0;
                else if (sscanf(line, "capture=%d", &v) == 1) {
                    if (v && !hook_state.captured) hook_state.capture_request = 1;
                    if (!v) hook_state.captured = 0; // re-arma p/ proxima orientacao
                }
            }
            fclose(f);
        }
    }
}

// Returns true if a route was read; fills gps_side/dist/deg for the next
// junction-flagged node ahead of the nearest route node.
static bool gps_poll(Entity vehicle)
{
    gps_side = 0; gps_dist = 1e9; gps_deg = 0;
    uint64_t mgr, arr;
    if (!game_image || !mem_u64((uintptr_t)game_image + GPS_MANAGER_RVA, &mgr) || mgr < 0x10000) return false;
    uint8_t mask;
    if (!mem_read(mgr + 0xC, &mask, 1) || !mem_u64(mgr + 0x30, &arr) || arr < 0x10000) return false;
    // vehicle position
    uint64_t veh_args[] = {vehicle.a, vehicle.b, 1};
    uint64_t ret[4] = {0};
    if (!invoke(0x6C660BB25792A0FULL, 3, veh_args, 4, ret)) return false; // GET_ENTITY_COORDS
    float px, py; memcpy(&px, ret, 4); memcpy(&py, (char *)ret + 4, 4);
    for (int slot = 0; slot < 8; slot++) {
        if (!(mask & (1 << slot))) continue;
        uint64_t has_args[] = {(uint64_t)slot};
        uint64_t r;
        if (!invoke(0xA62271C0366ECBA9ULL, 1, has_args, 1, &r) || !(r & 0xFF)) continue;
        if (!invoke(0x5A9D873E78161EBAULL, 1, has_args, 1, &r)) continue;
        int count = (int)(int32_t)r;
        if (count < 2 || count > 2561) continue;
        uintptr_t sd = (uintptr_t)arr + (uintptr_t)slot * 0x2FB90 + 0x10;
        int32_t mem_count;
        if (!mem_read(sd, &mem_count, 4) || mem_count != count) continue;
        static float pts[2561][2];
        static uint8_t flags[2561];
        bool ok = true;
        for (int i = 0; i < count && ok; i++) {
            float v4[4];
            ok = mem_read(sd + 0x90 + (uintptr_t)i * 16, v4, 16);
            pts[i][0] = v4[0]; pts[i][1] = v4[1];
            if (!isfinite(pts[i][0]) || !isfinite(pts[i][1])) ok = false;
        }
        if (!ok || !mem_read(sd + 0x172B4, flags, (size_t)count)) continue;
        int best = 0; double best_d = 1e30;
        for (int i = 0; i < count; i++) {
            double dx = pts[i][0] - px, dy = pts[i][1] - py, d = dx*dx + dy*dy;
            if (d < best_d) { best_d = d; best = i; }
        }
        if (best_d > 60.0 * 60.0) return true; // off route: no maneuver
        double along = 0;
        for (int k = best + 1; k + 1 < count; k++) {
            along += hypot(pts[k][0] - pts[k-1][0], pts[k][1] - pts[k-1][1]);
            if (along > 200) break;
            if (!(flags[k] & 1)) continue;
            // incoming heading (30 m back) vs outgoing (40 m ahead)
            int a = k; double back = 0;
            while (a > 0 && back < 30) { back += hypot(pts[a][0]-pts[a-1][0], pts[a][1]-pts[a-1][1]); a--; }
            int b = k; double fwd = 0;
            while (b + 1 < count && fwd < 40) { fwd += hypot(pts[b+1][0]-pts[b][0], pts[b+1][1]-pts[b][1]); b++; }
            double hx = pts[k][0]-pts[a][0], hy = pts[k][1]-pts[a][1];
            double hl = hypot(hx, hy); if (hl < 1e-4) continue; hx/=hl; hy/=hl;
            double dx = pts[b][0]-pts[k][0], dy = pts[b][1]-pts[k][1];
            double deg = atan2(hx*dy - hy*dx, fmax(0.1, dx*hx + dy*hy)) * 57.29577951308232;
            if (fabs(deg) < 25) continue; // gentle bend, not a turn
            gps_side = deg > 0 ? 1 : 2;
            gps_dist = along;
            gps_deg = deg;
            return true;
        }
        return true;
    }
    return false;
}

static void head_update(Entity vehicle, double dt)
{
    head_poll += dt;
    if (head_poll >= 0.2) {
        head_poll = 0;
        head_read_command();
        gps_poll(vehicle);
        if (hook_state.captured) {
            for (int base = 0; base < 32; base += 8)
                log_line(VISE_LOG_INFO,
                    "FourthCam framecap [%02d] %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f",
                    base * 4,
                    hook_state.capture_buf[base], hook_state.capture_buf[base+1],
                    hook_state.capture_buf[base+2], hook_state.capture_buf[base+3],
                    hook_state.capture_buf[base+4], hook_state.capture_buf[base+5],
                    hook_state.capture_buf[base+6], hook_state.capture_buf[base+7]);
            hook_state.captured = 0;
        }
    }
    if (fabs(head_stick) > 0.25) head_suppress = 1.0;
    if (head_suppress > 0) head_suppress -= dt;
    double target = 0;
    if (head_mode == 1 && head_suppress <= 0 && head_indicator != 0 &&
        head_indicator == gps_side && gps_dist <= 15.0)
        target = fmax(-25.0, fmin(25.0, gps_deg * 0.35));
    double omega = 1925.0 / 600.0, step_dt = fmin(dt, 0.05);
    double error = head_yaw - target;
    double step = (head_rate + omega * error) * step_dt;
    double decay = exp(-omega * step_dt);
    head_rate = (head_rate - omega * step) * decay;
    head_yaw = target + (error + step) * decay;
    hook_state.yaw_deg = (float)head_yaw;
}

VISE_PLUGIN_ENTRY(const vise_host_api_v1 *api, vise_plugin_info_v1 *info)
{
    if (!vise_host_compatible(api)) return VISE_ERR_ABI_MISMATCH;
    if (!info || (info->size && info->size < sizeof *info) || !api->log || !api->target_image ||
        !api->register_tick || !api->unregister_tick || !api->invoke_native || !api->is_menu_open)
        return VISE_ERR_INVALID_ARG;
    *info = (vise_plugin_info_v1){sizeof *info, VISE_ABI_MAJOR, VISE_ABI_MINOR,
                                 VIEW("FourthCamFov"), VIEW(VERSION_STRING), VIEW("FourthCamFov")};
    if (instance) return VISE_ERR_ALREADY_REGISTERED;
    host = api;
    vise_target_image_info_v1 image = {.size=sizeof image};
    if (api->target_image(api->ctx, &image) != VISE_OK ||
        !image.build.data || image.build.len != 7 || memcmp(image.build.data, "1.0.2.1", 7) ||
        !image.base_address || image.image_size != 184995840 || image.coff_timestamp != 0x6AF783D4) {
        log_line(VISE_LOG_ERROR, "FourthCam blocked: unknown target, require 1.0.2.1");
        return VISE_ERR_NOT_SUPPORTED;
    }
    HANDLE lock = CreateMutexW(NULL, FALSE, L"Local\\FourthCamFov.plugin");
    if (!lock || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (lock) CloseHandle(lock);
        log_line(VISE_LOG_ERROR, "FourthCam blocked: plugin conflict");
        return VISE_ERR_ALREADY_REGISTERED;
    }
    instance = lock;
    curve = (Curve){0};
    hook_state.enabled = 0;
    game_image = (BYTE *)(uintptr_t)image.base_address;
    bool ok = hook_install(game_image, (DWORD)image.image_size);
    log_line(VISE_LOG_INFO, "FourthCam: dynamic FOV %s", ok ? "available" : "unsupported host");
    vise_status_t status = api->register_tick(api->ctx, tick, NULL, &handle);
    if (status != VISE_OK || !vise_handle_valid(handle)) {
        hook_remove();
        CloseHandle(instance);
        instance = NULL;
        log_line(VISE_LOG_ERROR, "FourthCam blocked: registration failed");
        return status == VISE_OK ? VISE_ERR_UNAVAILABLE : status;
    }
    log_line(VISE_LOG_INFO, "FourthCamFov " VERSION_STRING " ABI=%u.%u game=1.0.2.1",
             api->abi_major, api->abi_minor);
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1 *api)
{
    if (api != host || !instance) return;
    api->unregister_tick(api->ctx, handle);
    hook_remove();
    handle = (vise_handle_t){0};
    CloseHandle(instance);
    instance = NULL;
    host = NULL;
}
