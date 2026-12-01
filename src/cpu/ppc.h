// PowerPC 603e interpreter (our own code; behaviour from the PowerPC
// architecture and the 603e user's manual). Big-endian, 32-bit.
// Address translation is not modelled: the program runs with effective =
// physical addresses (Model 3 games map 1:1 with BATs; checked in the trace).
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace ppc {

// The memory the CPU sees. Fast pages (64 KB) point straight at host memory
// holding big-endian bytes; the rest goes to the slow handlers.
struct Bus {
    static constexpr int PAGE_BITS = 16;
    static constexpr uint32_t PAGE_MASK = (1u << PAGE_BITS) - 1;
    uint8_t* rpage[1u << (32 - PAGE_BITS)] = {};
    uint8_t* wpage[1u << (32 - PAGE_BITS)] = {};

    virtual ~Bus() = default;
    virtual uint8_t  io_r8(uint32_t a) = 0;
    virtual uint16_t io_r16(uint32_t a) = 0;
    virtual uint32_t io_r32(uint32_t a) = 0;
    virtual uint64_t io_r64(uint32_t a) = 0;
    virtual void io_w8(uint32_t a, uint8_t v) = 0;
    virtual void io_w16(uint32_t a, uint16_t v) = 0;
    virtual void io_w32(uint32_t a, uint32_t v) = 0;
    virtual void io_w64(uint32_t a, uint64_t v) = 0;

    void map(uint32_t start, uint32_t size, uint8_t* host, bool writable) {
        for (uint32_t off = 0; off < size; off += 1u << PAGE_BITS) {
            rpage[(start + off) >> PAGE_BITS] = host + off;
            wpage[(start + off) >> PAGE_BITS] = writable ? host + off : nullptr;
        }
    }
    void unmap(uint32_t start, uint32_t size) {
        for (uint32_t off = 0; off < size; off += 1u << PAGE_BITS) {
            rpage[(start + off) >> PAGE_BITS] = nullptr;
            wpage[(start + off) >> PAGE_BITS] = nullptr;
        }
    }

    inline uint8_t r8(uint32_t a) {
        if (uint8_t* p = rpage[a >> PAGE_BITS]) return p[a & PAGE_MASK];
        return io_r8(a);
    }
    inline uint16_t r16(uint32_t a) {
        uint8_t* p = rpage[a >> PAGE_BITS];
        if (p && (a & PAGE_MASK) <= PAGE_MASK - 1) { p += a & PAGE_MASK; return uint16_t(p[0] << 8 | p[1]); }
        if (p) return uint16_t(r8(a) << 8 | r8(a + 1));
        return io_r16(a);
    }
    inline uint32_t r32(uint32_t a) {
        uint8_t* p = rpage[a >> PAGE_BITS];
        if (p && (a & PAGE_MASK) <= PAGE_MASK - 3) { uint32_t v; memcpy(&v, p + (a & PAGE_MASK), 4); return __builtin_bswap32(v); }
        if (p) return uint32_t(r16(a)) << 16 | r16(a + 2);
        return io_r32(a);
    }
    inline uint64_t r64(uint32_t a) {
        uint8_t* p = rpage[a >> PAGE_BITS];
        if (p && (a & PAGE_MASK) <= PAGE_MASK - 7) { uint64_t v; memcpy(&v, p + (a & PAGE_MASK), 8); return __builtin_bswap64(v); }
        if (p) return uint64_t(r32(a)) << 32 | r32(a + 4);
        return io_r64(a);
    }
    inline void w8(uint32_t a, uint8_t v) {
        if (uint8_t* p = wpage[a >> PAGE_BITS]) { p[a & PAGE_MASK] = v; return; }
        io_w8(a, v);
    }
    inline void w16(uint32_t a, uint16_t v) {
        uint8_t* p = wpage[a >> PAGE_BITS];
        if (p && (a & PAGE_MASK) <= PAGE_MASK - 1) { p += a & PAGE_MASK; p[0] = v >> 8; p[1] = uint8_t(v); return; }
        if (p) { w8(a, v >> 8); w8(a + 1, uint8_t(v)); return; }
        io_w16(a, v);
    }
    inline void w32(uint32_t a, uint32_t v) {
        uint8_t* p = wpage[a >> PAGE_BITS];
        if (p && (a & PAGE_MASK) <= PAGE_MASK - 3) { v = __builtin_bswap32(v); memcpy(p + (a & PAGE_MASK), &v, 4); return; }
        if (p) { w16(a, v >> 16); w16(a + 2, uint16_t(v)); return; }
        io_w32(a, v);
    }
    inline void w64(uint32_t a, uint64_t v) {
        uint8_t* p = wpage[a >> PAGE_BITS];
        if (p && (a & PAGE_MASK) <= PAGE_MASK - 7) { v = __builtin_bswap64(v); memcpy(p + (a & PAGE_MASK), &v, 8); return; }
        if (p) { w32(a, uint32_t(v >> 32)); w32(a + 4, uint32_t(v)); return; }
        io_w64(a, v);
    }
};

// MSR bits
enum : uint32_t {
    MSR_POW = 1u << 18, MSR_ILE = 1u << 16, MSR_EE = 1u << 15, MSR_PR = 1u << 14,
    MSR_FP = 1u << 13, MSR_ME = 1u << 12, MSR_FE0 = 1u << 11, MSR_SE = 1u << 10,
    MSR_BE = 1u << 9, MSR_FE1 = 1u << 8, MSR_IP = 1u << 6, MSR_IR = 1u << 5,
    MSR_DR = 1u << 4, MSR_RI = 1u << 1, MSR_LE = 1u << 0,
};

struct State {
    uint32_t r[32];
    double f[32];
    uint32_t pc, lr, ctr, cr, msr, fpscr;
    uint32_t xer_so, xer_ov, xer_ca, xer_bc; // XER split: SO, OV, CA (0/1), byte count
    uint32_t srr0, srr1, sprg[4], dar, dsisr, dec, sdr1, ear;
    uint64_t tb;
    uint32_t hid0, hid1, hid2, iabr, pvr;
    uint32_t ibat[8], dbat[8], sr[16];
    uint32_t dmiss, dcmp, hash1, hash2, imiss, icmp, rpa;
    uint32_t reserve, reserve_addr;
};

class Cpu {
public:
    State s{};
    Bus* bus = nullptr;
    bool irq_line = false;        // external interrupt input (level)
    uint64_t cycles = 0;          // instructions run (1 per instruction)
    uint32_t tb_divider = 4;      // time base / DEC tick every N cycles (bus/4)
    uint32_t tb_frac = 0;
    bool dec_pending = false;
    // optional trace hook: called before each instruction
    void (*trace)(Cpu&, uint32_t pc, uint32_t op, void* user) = nullptr;
    void* trace_user = nullptr;
    // unknown-instruction report (pc, op); default prints once
    uint32_t unknown_count = 0;

    void reset();
    // run until `cycles` >= target (or a stop request)
    void run(uint64_t target);
    bool stop = false;

    uint32_t get_xer() const {
        return (s.xer_so << 31) | (s.xer_ov << 30) | (s.xer_ca << 29) | s.xer_bc;
    }
    void set_xer(uint32_t v) {
        s.xer_so = v >> 31 & 1; s.xer_ov = v >> 30 & 1; s.xer_ca = v >> 29 & 1; s.xer_bc = v & 0x7f;
    }

private:
    void exception(uint32_t vector, uint32_t srr1_bits, uint32_t return_pc);
    void step(uint32_t op);
    void op19(uint32_t op);
    void op31(uint32_t op);
    void op59(uint32_t op);
    void op63(uint32_t op);
    uint32_t mfspr(uint32_t spr);
    void mtspr(uint32_t spr, uint32_t v);
    void unknown(uint32_t op);
    void tick(uint32_t n);
    uint32_t skip_delay_loop(uint32_t pc, uint32_t op, uint64_t target);
    bool skip_loops = getenv("BASS_NO_LOOP_SKIP") == nullptr; // the delay-loop fast path (on)
    inline void set_cr0(uint32_t v) {
        uint32_t c = (int32_t)v < 0 ? 8 : (v ? 4 : 2);
        s.cr = (s.cr & 0x0fffffff) | ((c | s.xer_so) << 28);
    }
    void set_cr1() { s.cr = (s.cr & 0xf0ffffff) | ((s.fpscr >> 28) << 24); }
    void fp_result_flags(double d);
    uint32_t next_pc = 0;
};

} // namespace ppc
