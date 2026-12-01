// PowerPC 603e interpreter (our own code). See ppc.h.
#include "ppc.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cfenv>
#include <limits>

namespace ppc {

namespace {
inline uint32_t rotl(uint32_t v, uint32_t n) { n &= 31; return n ? (v << n) | (v >> (32 - n)) : v; }
// mask from bit mb to bit me (IBM numbering, bit 0 = MSB), wrapping
inline uint32_t mask(uint32_t mb, uint32_t me) {
    uint32_t a = 0xffffffffu >> mb;
    uint32_t b = me == 31 ? 0xffffffffu : ~(0xffffffffu >> (me + 1));
    return mb <= me ? (a & b) : (a | b);
}
inline int32_t simm(uint32_t op) { return int16_t(op & 0xffff); }
inline uint32_t uimm(uint32_t op) { return op & 0xffff; }
#define RD ((op >> 21) & 31)
#define RA ((op >> 16) & 31)
#define RB ((op >> 11) & 31)
#define RC ((op >> 6) & 31)
#define RCBIT (op & 1)
inline uint64_t dbits(double d) { uint64_t u; memcpy(&u, &d, 8); return u; }
inline double bitsd(uint64_t u) { double d; memcpy(&d, &u, 8); return d; }
inline float bitsf(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
inline uint32_t fbits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
inline double rs(double d) { return double(float(d)); } // round to single
}

void Cpu::reset() {
    State z{};
    s = z;
    s.pvr = 0x00060103;     // 603e (MAME's value for its PPC603E)
    s.msr = MSR_IP;         // vectors at 0xFFF00000 after reset
    s.pc = 0xfff00100;      // system reset vector
    cycles = 0;
    tb_frac = 0;
    dec_pending = false;
    irq_line = false;
}

void Cpu::tick(uint32_t n) {
    cycles += n;
    tb_frac += n;
    if (tb_frac < tb_divider) return;
    uint32_t t = tb_frac / tb_divider;
    tb_frac -= t * tb_divider;
    s.tb += t;
    uint32_t old = s.dec;
    s.dec = old - t;
    if (t > old) dec_pending = true; // passed 0 -> -1: bit 0 set
}

// A count-down delay loop, `addic. rN,rN,-1` then `bne- .-4`: the game's
// boot waits in two of these (0x05000000 turns each, ~2.5 s). Its turns are
// run here in one step, with the same cycles and timer ticks, leaving the
// last two to run normally (so CR0 and XER[CA] end as they would). Stops
// short of the decrementer going negative while interrupts are on.
uint32_t Cpu::skip_delay_loop(uint32_t pc, uint32_t op, uint64_t target) {
    if ((op & 0xfc00ffffu) != 0x3400ffffu || ((op >> 21) & 31) != ((op >> 16) & 31)) return 0;
    if (bus->r32(pc + 4) != 0x4082fffcu) return 0;
    uint32_t& r = s.r[(op >> 21) & 31];
    if (r <= 2 || target <= cycles) return 0;
    uint64_t k = std::min<uint64_t>(r - 2, (target - cycles) / 2);
    if ((s.msr & MSR_EE) && int32_t(s.dec) >= 0)
        k = std::min<uint64_t>(k, (uint64_t(s.dec) * tb_divider) / 2);
    if (k == 0) return 0;
    r -= uint32_t(k);
    tick(uint32_t(k * 2));
    return uint32_t(k);
}

void Cpu::exception(uint32_t vector, uint32_t srr1_bits, uint32_t return_pc) {
    s.srr0 = return_pc;
    s.srr1 = (s.msr & 0x87c0ff73u) | srr1_bits;
    uint32_t keep = s.msr & (MSR_IP | MSR_ME);
    if (s.msr & MSR_ILE) keep |= MSR_LE | MSR_ILE;
    s.msr = keep;
    s.pc = ((s.msr & MSR_IP) ? 0xfff00000u : 0) | vector;
}

void Cpu::unknown(uint32_t op) {
    if (unknown_count++ < 20)
        fprintf(stderr, "ppc: unknown instruction %08x at %08x\n", op, s.pc - 4);
    exception(0x700, 0x80000, s.pc - 4);
}

void Cpu::run(uint64_t target) {
    stop = false;
    while (cycles < target && !stop) {
        if (s.msr & MSR_EE) {
            if (dec_pending) { dec_pending = false; exception(0x900, 0, s.pc); }
            else if (irq_line) exception(0x500, 0, s.pc);
        }
        uint32_t pc = s.pc;
        uint32_t op = bus->r32(pc);
        if (!trace && skip_loops && (op >> 26) == 13 && skip_delay_loop(pc, op, target)) continue;
        if (trace) trace(*this, pc, op, trace_user);
        s.pc = pc + 4;
        step(op);
        tick(1);
    }
}

uint32_t Cpu::mfspr(uint32_t spr) {
    switch (spr) {
    case 1: return get_xer();
    case 8: return s.lr;
    case 9: return s.ctr;
    case 18: return s.dsisr;
    case 19: return s.dar;
    case 22: return s.dec;
    case 25: return s.sdr1;
    case 26: return s.srr0;
    case 27: return s.srr1;
    case 268: return uint32_t(s.tb);
    case 269: return uint32_t(s.tb >> 32);
    case 272: case 273: case 274: case 275: return s.sprg[spr - 272];
    case 282: return s.ear;
    case 287: return s.pvr;
    case 976: return s.dmiss; case 977: return s.dcmp; case 978: return s.hash1;
    case 979: return s.hash2; case 980: return s.imiss; case 981: return s.icmp;
    case 982: return s.rpa;
    case 1008: return s.hid0;
    case 1009: return s.hid1;
    case 1010: return s.iabr;
    case 1013: return 0; // DABR
    case 1023: return 0; // PIR
    default:
        if (spr >= 528 && spr <= 535) return s.ibat[spr - 528];
        if (spr >= 536 && spr <= 543) return s.dbat[spr - 536];
        if (unknown_count++ < 20) fprintf(stderr, "ppc: mfspr %u at %08x\n", spr, s.pc - 4);
        return 0;
    }
}

void Cpu::mtspr(uint32_t spr, uint32_t v) {
    switch (spr) {
    case 1: set_xer(v); break;
    case 8: s.lr = v; break;
    case 9: s.ctr = v; break;
    case 18: s.dsisr = v; break;
    case 19: s.dar = v; break;
    case 22: s.dec = v; break;
    case 25: s.sdr1 = v; break;
    case 26: s.srr0 = v; break;
    case 27: s.srr1 = v; break;
    case 272: case 273: case 274: case 275: s.sprg[spr - 272] = v; break;
    case 282: s.ear = v; break;
    case 284: s.tb = (s.tb & 0xffffffff00000000ull) | v; break;
    case 285: s.tb = (s.tb & 0xffffffffull) | (uint64_t(v) << 32); break;
    case 976: s.dmiss = v; break; case 977: s.dcmp = v; break; case 978: s.hash1 = v; break;
    case 979: s.hash2 = v; break; case 980: s.imiss = v; break; case 981: s.icmp = v; break;
    case 982: s.rpa = v; break;
    case 1008: s.hid0 = v; break;
    case 1009: s.hid1 = v; break;
    case 1010: s.iabr = v; break;
    case 1013: case 1023: break;
    default:
        if (spr >= 528 && spr <= 535) { s.ibat[spr - 528] = v; break; }
        if (spr >= 536 && spr <= 543) { s.dbat[spr - 536] = v; break; }
        if (unknown_count++ < 20) fprintf(stderr, "ppc: mtspr %u <- %08x at %08x\n", spr, v, s.pc - 4);
        break;
    }
}

void Cpu::step(uint32_t op) {
    uint32_t* r = s.r;
    switch (op >> 26) {
    case 3: { // twi
        int32_t a = int32_t(r[RA]), b = simm(op);
        uint32_t to = RD;
        if (((to & 16) && a < b) || ((to & 8) && a > b) || ((to & 4) && a == b) ||
            ((to & 2) && uint32_t(a) < uint32_t(b)) || ((to & 1) && uint32_t(a) > uint32_t(b)))
            exception(0x700, 0x20000, s.pc - 4);
        break;
    }
    case 7: r[RD] = uint32_t(int32_t(r[RA]) * simm(op)); break; // mulli
    case 8: { // subfic
        uint32_t a = r[RA], i = uint32_t(simm(op));
        r[RD] = i - a;
        s.xer_ca = uint32_t((uint64_t(~a) + i + 1) >> 32);
        break;
    }
    case 10: { // cmpli
        uint32_t a = r[RA], b = uimm(op);
        uint32_t c = a < b ? 8 : a > b ? 4 : 2;
        uint32_t sh = (7 - (RD >> 2)) * 4;
        s.cr = (s.cr & ~(15u << sh)) | ((c | s.xer_so) << sh);
        break;
    }
    case 11: { // cmpi
        int32_t a = int32_t(r[RA]), b = simm(op);
        uint32_t c = a < b ? 8 : a > b ? 4 : 2;
        uint32_t sh = (7 - (RD >> 2)) * 4;
        s.cr = (s.cr & ~(15u << sh)) | ((c | s.xer_so) << sh);
        break;
    }
    case 12: case 13: { // addic, addic.
        uint32_t a = r[RA], i = uint32_t(simm(op));
        uint32_t d = a + i;
        s.xer_ca = d < a;
        r[RD] = d;
        if (op >> 26 == 13) set_cr0(d);
        break;
    }
    case 14: r[RD] = (RA ? r[RA] : 0) + uint32_t(simm(op)); break; // addi
    case 15: r[RD] = (RA ? r[RA] : 0) + (uimm(op) << 16); break;   // addis
    case 16: { // bc
        uint32_t bo = RD, bi = RA;
        if (!(bo & 4)) s.ctr--;
        bool ctr_ok = (bo & 4) || ((s.ctr != 0) ^ ((bo >> 1) & 1));
        bool cond_ok = (bo & 16) || (((s.cr >> (31 - bi)) & 1) == ((bo >> 3) & 1));
        if (ctr_ok && cond_ok) {
            uint32_t target = uint32_t(int32_t(int16_t(op & 0xfffc)));
            if (!(op & 2)) target += s.pc - 4;
            if (op & 1) s.lr = s.pc;
            s.pc = target;
        } else if (op & 1) s.lr = s.pc;
        break;
    }
    case 17: exception(0xc00, 0, s.pc); break; // sc
    case 18: { // b
        uint32_t target = uint32_t((int32_t(op << 6) >> 6) & ~3);
        if (!(op & 2)) target += s.pc - 4;
        if (op & 1) s.lr = s.pc;
        s.pc = target;
        break;
    }
    case 19: op19(op); break;
    case 20: { // rlwimi
        uint32_t m = mask((op >> 6) & 31, (op >> 1) & 31);
        uint32_t v = (rotl(r[RD], RB) & m) | (r[RA] & ~m);
        r[RA] = v;
        if (RCBIT) set_cr0(v);
        break;
    }
    case 21: { // rlwinm
        uint32_t v = rotl(r[RD], RB) & mask((op >> 6) & 31, (op >> 1) & 31);
        r[RA] = v;
        if (RCBIT) set_cr0(v);
        break;
    }
    case 23: { // rlwnm
        uint32_t v = rotl(r[RD], r[RB] & 31) & mask((op >> 6) & 31, (op >> 1) & 31);
        r[RA] = v;
        if (RCBIT) set_cr0(v);
        break;
    }
    case 24: r[RA] = r[RD] | uimm(op); break;
    case 25: r[RA] = r[RD] | (uimm(op) << 16); break;
    case 26: r[RA] = r[RD] ^ uimm(op); break;
    case 27: r[RA] = r[RD] ^ (uimm(op) << 16); break;
    case 28: r[RA] = r[RD] & uimm(op); set_cr0(r[RA]); break;
    case 29: r[RA] = r[RD] & (uimm(op) << 16); set_cr0(r[RA]); break;
    case 31: op31(op); break;
#define EA_D ((RA ? r[RA] : 0) + uint32_t(simm(op)))
#define EA_DU (r[RA] + uint32_t(simm(op)))
    case 32: r[RD] = bus->r32(EA_D); break;
    case 33: { uint32_t ea = EA_DU; r[RD] = bus->r32(ea); r[RA] = ea; break; }
    case 34: r[RD] = bus->r8(EA_D); break;
    case 35: { uint32_t ea = EA_DU; r[RD] = bus->r8(ea); r[RA] = ea; break; }
    case 36: bus->w32(EA_D, r[RD]); break;
    case 37: { uint32_t ea = EA_DU; bus->w32(ea, r[RD]); r[RA] = ea; break; }
    case 38: bus->w8(EA_D, uint8_t(r[RD])); break;
    case 39: { uint32_t ea = EA_DU; bus->w8(ea, uint8_t(r[RD])); r[RA] = ea; break; }
    case 40: r[RD] = bus->r16(EA_D); break;
    case 41: { uint32_t ea = EA_DU; r[RD] = bus->r16(ea); r[RA] = ea; break; }
    case 42: r[RD] = uint32_t(int16_t(bus->r16(EA_D))); break;
    case 43: { uint32_t ea = EA_DU; r[RD] = uint32_t(int16_t(bus->r16(ea))); r[RA] = ea; break; }
    case 44: bus->w16(EA_D, uint16_t(r[RD])); break;
    case 45: { uint32_t ea = EA_DU; bus->w16(ea, uint16_t(r[RD])); r[RA] = ea; break; }
    case 46: { uint32_t ea = EA_D; for (uint32_t i = RD; i < 32; i++, ea += 4) r[i] = bus->r32(ea); break; } // lmw
    case 47: { uint32_t ea = EA_D; for (uint32_t i = RD; i < 32; i++, ea += 4) bus->w32(ea, r[i]); break; } // stmw
#define FPCHECK if (!(s.msr & MSR_FP)) { exception(0x800, 0, s.pc - 4); break; }
    case 48: { FPCHECK s.f[RD] = bitsf(bus->r32(EA_D)); break; }
    case 49: { FPCHECK uint32_t ea = EA_DU; s.f[RD] = bitsf(bus->r32(ea)); r[RA] = ea; break; }
    case 50: { FPCHECK s.f[RD] = bitsd(bus->r64(EA_D)); break; }
    case 51: { FPCHECK uint32_t ea = EA_DU; s.f[RD] = bitsd(bus->r64(ea)); r[RA] = ea; break; }
    case 52: { FPCHECK bus->w32(EA_D, fbits(float(s.f[RD]))); break; }
    case 53: { FPCHECK uint32_t ea = EA_DU; bus->w32(ea, fbits(float(s.f[RD]))); r[RA] = ea; break; }
    case 54: { FPCHECK bus->w64(EA_D, dbits(s.f[RD])); break; }
    case 55: { FPCHECK uint32_t ea = EA_DU; bus->w64(ea, dbits(s.f[RD])); r[RA] = ea; break; }
    case 59: { FPCHECK op59(op); break; }
    case 63: { FPCHECK op63(op); break; }
    default: unknown(op); break;
    }
}

void Cpu::op19(uint32_t op) {
    uint32_t xo = (op >> 1) & 0x3ff;
    auto crbit = [&](uint32_t b) { return (s.cr >> (31 - b)) & 1; };
    auto setcrbit = [&](uint32_t b, uint32_t v) { s.cr = (s.cr & ~(1u << (31 - b))) | ((v & 1) << (31 - b)); };
    switch (xo) {
    case 0: { // mcrf
        uint32_t src = (s.cr >> ((7 - (RA >> 2)) * 4)) & 15;
        uint32_t sh = (7 - (RD >> 2)) * 4;
        s.cr = (s.cr & ~(15u << sh)) | (src << sh);
        break;
    }
    case 16: case 528: { // bclr, bcctr
        uint32_t bo = RD, bi = RA;
        if (xo == 16 && !(bo & 4)) s.ctr--;
        bool ctr_ok = xo == 528 || (bo & 4) || ((s.ctr != 0) ^ ((bo >> 1) & 1));
        bool cond_ok = (bo & 16) || (crbit(bi) == ((bo >> 3) & 1));
        uint32_t target = (xo == 16 ? s.lr : s.ctr) & ~3u;
        if (op & 1) s.lr = s.pc;
        if (ctr_ok && cond_ok) s.pc = target;
        break;
    }
    case 33: setcrbit(RD, ~(crbit(RA) | crbit(RB))); break;
    case 129: setcrbit(RD, crbit(RA) & ~crbit(RB)); break;
    case 193: setcrbit(RD, crbit(RA) ^ crbit(RB)); break;
    case 225: setcrbit(RD, ~(crbit(RA) & crbit(RB))); break;
    case 257: setcrbit(RD, crbit(RA) & crbit(RB)); break;
    case 289: setcrbit(RD, ~(crbit(RA) ^ crbit(RB))); break;
    case 417: setcrbit(RD, crbit(RA) | ~crbit(RB)); break;
    case 449: setcrbit(RD, crbit(RA) | crbit(RB)); break;
    case 50: // rfi
        s.msr = s.srr1 & 0x87c0ff73u;
        s.pc = s.srr0 & ~3u;
        break;
    case 150: break; // isync
    default: unknown(op); break;
    }
}

void Cpu::op31(uint32_t op) {
    uint32_t* r = s.r;
    uint32_t xo = (op >> 1) & 0x3ff;
    auto ea_x = [&]() { return (RA ? r[RA] : 0) + r[RB]; };
    auto ov = [&](bool o) { if (op & 0x400) { s.xer_ov = o; s.xer_so |= o; } };
    switch (xo) {
    case 0: case 32: { // cmp, cmpl
        uint32_t c;
        if (xo == 0) { int32_t a = r[RA], b = r[RB]; c = a < b ? 8 : a > b ? 4 : 2; }
        else { uint32_t a = r[RA], b = r[RB]; c = a < b ? 8 : a > b ? 4 : 2; }
        uint32_t sh = (7 - (RD >> 2)) * 4;
        s.cr = (s.cr & ~(15u << sh)) | ((c | s.xer_so) << sh);
        break;
    }
    case 4: { // tw
        int32_t a = r[RA], b = r[RB];
        uint32_t to = RD;
        if (((to & 16) && a < b) || ((to & 8) && a > b) || ((to & 4) && a == b) ||
            ((to & 2) && uint32_t(a) < uint32_t(b)) || ((to & 1) && uint32_t(a) > uint32_t(b)))
            exception(0x700, 0x20000, s.pc - 4);
        break;
    }
    case 8: case 520: { // subfc
        uint32_t a = r[RA], b = r[RB], d = b - a;
        s.xer_ca = (uint64_t(~a) + b + 1) >> 32;
        ov(((a ^ b) & (b ^ d)) >> 31);
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 10: case 522: { // addc
        uint32_t a = r[RA], b = r[RB], d = a + b;
        s.xer_ca = d < a; ov((~(a ^ b) & (a ^ d)) >> 31);
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 11: { uint32_t d = uint32_t((uint64_t(r[RA]) * r[RB]) >> 32); r[RD] = d; if (RCBIT) set_cr0(d); break; } // mulhwu
    case 75: { uint32_t d = uint32_t((int64_t(int32_t(r[RA])) * int32_t(r[RB])) >> 32); r[RD] = d; if (RCBIT) set_cr0(d); break; } // mulhw
    case 19: r[RD] = s.cr; break; // mfcr
    case 20: s.reserve = 1; s.reserve_addr = ea_x(); r[RD] = bus->r32(s.reserve_addr); break; // lwarx
    case 150: { // stwcx.
        uint32_t ea = ea_x();
        uint32_t c = s.xer_so;
        if (s.reserve) { bus->w32(ea, r[RD]); c |= 2; s.reserve = 0; }
        s.cr = (s.cr & 0x0fffffff) | (c << 28);
        break;
    }
    case 23: r[RD] = bus->r32(ea_x()); break;
    case 55: { uint32_t ea = r[RA] + r[RB]; r[RD] = bus->r32(ea); r[RA] = ea; break; }
    case 87: r[RD] = bus->r8(ea_x()); break;
    case 119: { uint32_t ea = r[RA] + r[RB]; r[RD] = bus->r8(ea); r[RA] = ea; break; }
    case 279: r[RD] = bus->r16(ea_x()); break;
    case 311: { uint32_t ea = r[RA] + r[RB]; r[RD] = bus->r16(ea); r[RA] = ea; break; }
    case 343: r[RD] = uint32_t(int16_t(bus->r16(ea_x()))); break;
    case 375: { uint32_t ea = r[RA] + r[RB]; r[RD] = uint32_t(int16_t(bus->r16(ea))); r[RA] = ea; break; }
    case 151: bus->w32(ea_x(), r[RD]); break;
    case 183: { uint32_t ea = r[RA] + r[RB]; bus->w32(ea, r[RD]); r[RA] = ea; break; }
    case 215: bus->w8(ea_x(), uint8_t(r[RD])); break;
    case 247: { uint32_t ea = r[RA] + r[RB]; bus->w8(ea, uint8_t(r[RD])); r[RA] = ea; break; }
    case 407: bus->w16(ea_x(), uint16_t(r[RD])); break;
    case 439: { uint32_t ea = r[RA] + r[RB]; bus->w16(ea, uint16_t(r[RD])); r[RA] = ea; break; }
    case 534: r[RD] = __builtin_bswap32(bus->r32(ea_x())); break; // lwbrx
    case 790: r[RD] = __builtin_bswap16(bus->r16(ea_x())); break; // lhbrx
    case 662: bus->w32(ea_x(), __builtin_bswap32(r[RD])); break; // stwbrx
    case 918: bus->w16(ea_x(), __builtin_bswap16(uint16_t(r[RD]))); break; // sthbrx
    case 24: { uint32_t n = r[RB] & 63; uint32_t d = n > 31 ? 0 : r[RD] << n; r[RA] = d; if (RCBIT) set_cr0(d); break; } // slw
    case 536: { uint32_t n = r[RB] & 63; uint32_t d = n > 31 ? 0 : r[RD] >> n; r[RA] = d; if (RCBIT) set_cr0(d); break; } // srw
    case 792: { // sraw
        uint32_t n = r[RB] & 63; int32_t v = r[RD];
        uint32_t d;
        if (n > 31) { d = v < 0 ? 0xffffffff : 0; s.xer_ca = v < 0; }
        else { d = uint32_t(v >> n); s.xer_ca = v < 0 && n && (uint32_t(v) << (32 - n)) != 0; }
        r[RA] = d; if (RCBIT) set_cr0(d); break;
    }
    case 824: { // srawi
        uint32_t n = RB; int32_t v = r[RD];
        uint32_t d = uint32_t(v >> n);
        s.xer_ca = v < 0 && n && (uint32_t(v) << (32 - n)) != 0;
        r[RA] = d; if (RCBIT) set_cr0(d); break;
    }
    case 26: { uint32_t d = r[RD] ? __builtin_clz(r[RD]) : 32; r[RA] = d; if (RCBIT) set_cr0(d); break; }
    case 28: { uint32_t d = r[RD] & r[RB]; r[RA] = d; if (RCBIT) set_cr0(d); break; }
    case 60: { uint32_t d = r[RD] & ~r[RB]; r[RA] = d; if (RCBIT) set_cr0(d); break; }
    case 124: { uint32_t d = ~(r[RD] | r[RB]); r[RA] = d; if (RCBIT) set_cr0(d); break; }
    case 284: { uint32_t d = ~(r[RD] ^ r[RB]); r[RA] = d; if (RCBIT) set_cr0(d); break; }
    case 316: { uint32_t d = r[RD] ^ r[RB]; r[RA] = d; if (RCBIT) set_cr0(d); break; }
    case 412: { uint32_t d = r[RD] | ~r[RB]; r[RA] = d; if (RCBIT) set_cr0(d); break; }
    case 444: { uint32_t d = r[RD] | r[RB]; r[RA] = d; if (RCBIT) set_cr0(d); break; }
    case 476: { uint32_t d = ~(r[RD] & r[RB]); r[RA] = d; if (RCBIT) set_cr0(d); break; }
    case 922: { uint32_t d = uint32_t(int16_t(r[RD])); r[RA] = d; if (RCBIT) set_cr0(d); break; }
    case 954: { uint32_t d = uint32_t(int8_t(r[RD])); r[RA] = d; if (RCBIT) set_cr0(d); break; }
    case 40: case 552: { // subf
        uint32_t a = r[RA], b = r[RB], d = b - a;
        ov(((a ^ b) & (b ^ d)) >> 31);
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 104: case 616: { // neg
        uint32_t a = r[RA], d = 0 - a;
        ov(a == 0x80000000u);
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 136: case 648: { // subfe
        uint32_t a = r[RA], b = r[RB];
        uint64_t t = uint64_t(~a) + b + s.xer_ca;
        uint32_t d = uint32_t(t); s.xer_ca = t >> 32;
        ov(((a ^ b) & (b ^ d)) >> 31);
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 138: case 650: { // adde
        uint32_t a = r[RA], b = r[RB];
        uint64_t t = uint64_t(a) + b + s.xer_ca;
        uint32_t d = uint32_t(t); s.xer_ca = t >> 32;
        ov((~(a ^ b) & (a ^ d)) >> 31);
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 200: case 712: { // subfze
        uint32_t a = r[RA];
        uint64_t t = uint64_t(~a) + s.xer_ca;
        uint32_t d = uint32_t(t); s.xer_ca = t >> 32;
        ov((a & d) >> 31);
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 202: case 714: { // addze
        uint32_t a = r[RA];
        uint64_t t = uint64_t(a) + s.xer_ca;
        uint32_t d = uint32_t(t); s.xer_ca = t >> 32;
        ov((~a & d) >> 31);
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 232: case 744: { // subfme
        uint32_t a = r[RA];
        uint64_t t = uint64_t(~a) + 0xffffffffull + s.xer_ca;
        uint32_t d = uint32_t(t); s.xer_ca = t >> 32;
        ov((~a & (~a ^ d)) >> 31);
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 234: case 746: { // addme
        uint32_t a = r[RA];
        uint64_t t = uint64_t(a) + 0xffffffffull + s.xer_ca;
        uint32_t d = uint32_t(t); s.xer_ca = t >> 32;
        ov((a & ~d) >> 31);
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 235: case 747: { // mullw
        int64_t p = int64_t(int32_t(r[RA])) * int32_t(r[RB]);
        uint32_t d = uint32_t(p);
        ov(p != int64_t(int32_t(d)));
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 266: case 778: { // add
        uint32_t a = r[RA], b = r[RB], d = a + b;
        ov((~(a ^ b) & (a ^ d)) >> 31);
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 459: case 971: { // divwu
        uint32_t a = r[RA], b = r[RB], d;
        if (b == 0) { d = 0; ov(true); } else { d = a / b; ov(false); }
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 491: case 1003: { // divw
        int32_t a = r[RA], b = r[RB]; uint32_t d;
        if (b == 0 || (a == INT32_MIN && b == -1)) { d = (a < 0 && b == 0) ? 0xffffffff : (b == 0 ? 0 : 0x80000000u); ov(true); }
        else { d = uint32_t(a / b); ov(false); }
        r[RD] = d; if (RCBIT) set_cr0(d); break;
    }
    case 83: r[RD] = s.msr; break; // mfmsr
    case 146: s.msr = r[RD]; break; // mtmsr
    case 144: { // mtcrf
        uint32_t crm = (op >> 12) & 0xff, m = 0;
        for (int i = 0; i < 8; i++) if (crm & (0x80 >> i)) m |= 0xf0000000u >> (i * 4);
        s.cr = (s.cr & ~m) | (r[RD] & m);
        break;
    }
    case 512: { // mcrxr
        uint32_t sh = (7 - (RD >> 2)) * 4;
        uint32_t v = (s.xer_so << 3) | (s.xer_ov << 2) | (s.xer_ca << 1);
        s.cr = (s.cr & ~(15u << sh)) | (v << sh);
        s.xer_so = s.xer_ov = s.xer_ca = 0;
        break;
    }
    case 339: r[RD] = mfspr(((op >> 16) & 31) | (((op >> 11) & 31) << 5)); break;
    case 467: mtspr(((op >> 16) & 31) | (((op >> 11) & 31) << 5), r[RD]); break;
    case 371: { // mftb
        uint32_t tbr = ((op >> 16) & 31) | (((op >> 11) & 31) << 5);
        r[RD] = tbr == 269 ? uint32_t(s.tb >> 32) : uint32_t(s.tb);
        break;
    }
    case 210: s.sr[(op >> 16) & 15] = r[RD]; break;  // mtsr
    case 242: s.sr[r[RB] >> 28] = r[RD]; break;      // mtsrin
    case 595: r[RD] = s.sr[(op >> 16) & 15]; break;  // mfsr
    case 659: r[RD] = s.sr[r[RB] >> 28]; break;      // mfsrin
    case 54: case 86: case 246: case 278: case 470: case 982: // dcbst dcbf dcbtst dcbt dcbi icbi
    case 306: case 370: case 566: case 598: case 854: case 978: case 1010: // tlbie tlbia tlbsync sync eieio tlbld tlbli
        break;
    case 1014: { // dcbz: zero the 32-byte block
        uint32_t ea = ea_x() & ~31u;
        for (int i = 0; i < 32; i += 8) bus->w64(ea + i, 0);
        break;
    }
    case 597: case 533: { // lswi, lswx
        uint32_t ea, n;
        if (xo == 597) { ea = RA ? r[RA] : 0; n = RB ? RB : 32; }
        else { ea = ea_x(); n = s.xer_bc; }
        uint32_t rd = RD - 1, i = 0;
        while (n > 0) {
            if (i == 0) { rd = (rd + 1) & 31; r[rd] = 0; }
            r[rd] |= uint32_t(bus->r8(ea)) << (24 - i);
            i = (i + 8) & 31; ea++; n--;
        }
        break;
    }
    case 725: case 661: { // stswi, stswx
        uint32_t ea, n;
        if (xo == 725) { ea = RA ? r[RA] : 0; n = RB ? RB : 32; }
        else { ea = ea_x(); n = s.xer_bc; }
        uint32_t rd = RD - 1, i = 0;
        while (n > 0) {
            if (i == 0) rd = (rd + 1) & 31;
            bus->w8(ea, uint8_t(r[rd] >> (24 - i)));
            i = (i + 8) & 31; ea++; n--;
        }
        break;
    }
    case 535: case 567: case 599: case 631: case 663: case 695: case 727: case 759: case 983: {
        if (!(s.msr & MSR_FP)) { exception(0x800, 0, s.pc - 4); break; }
        bool upd = xo == 567 || xo == 631 || xo == 695 || xo == 759;
        uint32_t ea = upd ? r[RA] + r[RB] : ea_x();
        switch (xo) {
        case 535: case 567: s.f[RD] = bitsf(bus->r32(ea)); break;
        case 599: case 631: s.f[RD] = bitsd(bus->r64(ea)); break;
        case 663: case 695: bus->w32(ea, fbits(float(s.f[RD]))); break;
        case 727: case 759: bus->w64(ea, dbits(s.f[RD])); break;
        case 983: bus->w32(ea, uint32_t(dbits(s.f[RD]))); break; // stfiwx
        }
        if (upd) r[RA] = ea;
        break;
    }
    case 310: r[RD] = bus->r32(ea_x()); break; // eciwx
    case 438: bus->w32(ea_x(), r[RD]); break;  // ecowx
    default: unknown(op); break;
    }
}

void Cpu::fp_result_flags(double d) {
    uint32_t fprf;
    if (std::isnan(d)) fprf = 0x11;
    else if (std::isinf(d)) fprf = d < 0 ? 0x09 : 0x05;
    else if (d == 0) fprf = std::signbit(d) ? 0x12 : 0x02;
    else if (std::fpclassify(d) == FP_SUBNORMAL) fprf = d < 0 ? 0x18 : 0x14;
    else fprf = d < 0 ? 0x08 : 0x04;
    s.fpscr = (s.fpscr & ~(0x1fu << 12)) | (fprf << 12);
}

void Cpu::op59(uint32_t op) {
    double* f = s.f;
    double a = f[RA], b = f[RB], c = f[RC], d;
    switch ((op >> 1) & 31) {
    case 18: d = rs(a / b); break;
    case 20: d = rs(a - b); break;
    case 21: d = rs(a + b); break;
    case 22: d = rs(std::sqrt(b)); break;
    case 24: d = rs(1.0 / b); break; // fres
    case 25: d = rs(a * c); break;
    case 28: d = rs(a * c - b); break;
    case 29: d = rs(a * c + b); break;
    case 30: d = rs(-(a * c - b)); break;
    case 31: d = rs(-(a * c + b)); break;
    default: unknown(op); return;
    }
    f[RD] = d;
    fp_result_flags(d);
    if (RCBIT) set_cr1();
}

void Cpu::op63(uint32_t op) {
    double* f = s.f;
    uint32_t xo5 = (op >> 1) & 31;
    if (xo5 >= 18 && xo5 != 24 && xo5 != 27 && xo5 != 19) {
        double a = f[RA], b = f[RB], c = f[RC], d;
        switch (xo5) {
        case 18: d = a / b; break;
        case 20: d = a - b; break;
        case 21: d = a + b; break;
        case 22: d = std::sqrt(b); break;
        case 23: d = (a >= 0.0) ? c : b; f[RD] = d; if (RCBIT) set_cr1(); return; // fsel (no flags)
        case 25: d = a * c; break;
        case 26: d = 1.0 / std::sqrt(b); break; // frsqrte
        case 28: d = a * c - b; break;
        case 29: d = a * c + b; break;
        case 30: d = -(a * c - b); break;
        case 31: d = -(a * c + b); break;
        default: unknown(op); return;
        }
        f[RD] = d;
        fp_result_flags(d);
        if (RCBIT) set_cr1();
        return;
    }
    uint32_t xo = (op >> 1) & 0x3ff;
    switch (xo) {
    case 0: case 32: { // fcmpu, fcmpo
        double a = f[RA], b = f[RB];
        uint32_t c = (std::isnan(a) || std::isnan(b)) ? 1 : a < b ? 8 : a > b ? 4 : 2;
        uint32_t sh = (7 - (RD >> 2)) * 4;
        s.cr = (s.cr & ~(15u << sh)) | (c << sh);
        s.fpscr = (s.fpscr & ~(0xfu << 12)) | (c << 12);
        return;
    }
    case 12: f[RD] = rs(f[RB]); fp_result_flags(f[RD]); break; // frsp
    case 14: case 15: { // fctiw, fctiwz
        double b = f[RB];
        int64_t v;
        if (std::isnan(b)) v = INT32_MIN;
        else {
            double t;
            uint32_t rn = xo == 15 ? 1 : (s.fpscr & 3);
            switch (rn) {
            case 0: t = std::nearbyint(b); break; // host default: nearest even
            case 1: t = std::trunc(b); break;
            case 2: t = std::ceil(b); break;
            default: t = std::floor(b); break;
            }
            if (t > 2147483647.0) v = INT32_MAX;
            else if (t < -2147483648.0) v = INT32_MIN;
            else v = int64_t(t);
        }
        f[RD] = bitsd(0xfff8000000000000ull | uint32_t(int32_t(v)));
        break;
    }
    case 38: s.fpscr |= 0x80000000u >> RD; break;   // mtfsb1
    case 70: s.fpscr &= ~(0x80000000u >> RD); break; // mtfsb0
    case 40: f[RD] = -f[RB]; break;
    case 72: f[RD] = f[RB]; break;
    case 136: f[RD] = -std::fabs(f[RB]); break;
    case 264: f[RD] = std::fabs(f[RB]); break;
    case 64: { // mcrfs
        uint32_t shs = (7 - (RA >> 2)) * 4, shd = (7 - (RD >> 2)) * 4;
        uint32_t v = (s.fpscr >> shs) & 15;
        s.cr = (s.cr & ~(15u << shd)) | (v << shd);
        s.fpscr &= ~((15u << shs) & 0x9ff80700u);
        return;
    }
    case 134: { // mtfsfi
        uint32_t sh = (7 - (RD >> 2)) * 4;
        s.fpscr = (s.fpscr & ~(15u << sh)) | (((op >> 12) & 15) << sh);
        break;
    }
    case 583: f[RD] = bitsd(0xfff8000000000000ull | s.fpscr); break; // mffs
    case 711: { // mtfsf
        uint32_t fm = (op >> 17) & 0xff, m = 0;
        for (int i = 0; i < 8; i++) if (fm & (0x80 >> i)) m |= 0xf0000000u >> (i * 4);
        s.fpscr = (s.fpscr & ~m) | (uint32_t(dbits(f[RB])) & m);
        break;
    }
    default: unknown(op); return;
    }
    if (RCBIT) set_cr1();
}

} // namespace ppc
