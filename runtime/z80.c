/* A small Z80 interpreter for the sound CPU.
   An opcode is read as three fields: x = bits 7-6, y = bits 5-3, z = bits 2-0 (p = y / 2, q = y & 1).
   'index' is 0 normally, or points at IX or IY after a DD or FD prefix, which then stands in for HL. */
#include <string.h>

#include "z80.h"

enum { FC = 0x01, FN = 0x02, FP = 0x04, FX = 0x08, FH = 0x10, FY = 0x20, FZ = 0x40, FS = 0x80 };

#define A  z->r[Z80_A]
#define F  z->r[Z80_F]
#define B  z->r[Z80_B]
#define C  z->r[Z80_C]

void z80_reset(z80_cpu *z)
{
    z80_cpu old = *z;
    memset(z, 0, sizeof(*z));
    z->read = old.read;
    z->write = old.write;
    z->in = old.in;
    z->out = old.out;
    z->irq_line = old.irq_line;
    z->irq_data = old.irq_data;
    memset(z->r, 0xff, sizeof(z->r));
    z->sp = 0xffff;
}

/* ---- bus and register pairs ---- */

static uint8_t fetch(z80_cpu *z) { return z->read(z->pc++); }

static uint16_t fetch16(z80_cpu *z)
{
    const uint8_t low = fetch(z);
    return (uint16_t)(low | fetch(z) << 8);
}

static uint16_t read16(z80_cpu *z, uint16_t at)
{
    const uint8_t low = z->read(at);
    return (uint16_t)(low | z->read((uint16_t)(at + 1)) << 8);
}

static void write16(z80_cpu *z, uint16_t at, uint16_t value)
{
    z->write(at, (uint8_t)value);
    z->write((uint16_t)(at + 1), (uint8_t)(value >> 8));
}

static void push(z80_cpu *z, uint16_t value)
{
    z->write(--z->sp, (uint8_t)(value >> 8));
    z->write(--z->sp, (uint8_t)value);
}

static uint16_t pop(z80_cpu *z)
{
    const uint16_t value = read16(z, z->sp);
    z->sp += 2;
    return value;
}

static uint16_t pair(const z80_cpu *z, int high) { return (uint16_t)(z->r[high] << 8 | z->r[high + 1]); }

static void set_pair(z80_cpu *z, int high, uint16_t value)
{
    z->r[high] = (uint8_t)(value >> 8);
    z->r[high + 1] = (uint8_t)value;
}

/* BC DE HL SP */
static uint16_t rp(z80_cpu *z, int p, const uint16_t *index)
{
    if (p == 3) return z->sp;
    if (p == 2 && index) return *index;
    return pair(z, p * 2);
}

static void set_rp(z80_cpu *z, int p, uint16_t *index, uint16_t value)
{
    if (p == 3) z->sp = value;
    else if (p == 2 && index) *index = value;
    else set_pair(z, p * 2, value);
}

/* registers 0-5 and 7; 4 and 5 are the halves of IX or IY under a prefix */
static uint8_t reg(z80_cpu *z, int n, const uint16_t *index)
{
    if (index && n == 4) return (uint8_t)(*index >> 8);
    if (index && n == 5) return (uint8_t)*index;
    return z->r[n];
}

static void set_reg(z80_cpu *z, int n, uint16_t *index, uint8_t value)
{
    if (index && n == 4) *index = (uint16_t)((*index & 0x00ff) | value << 8);
    else if (index && n == 5) *index = (uint16_t)((*index & 0xff00) | value);
    else z->r[n] = value;
}

/* ---- arithmetic ---- */

static uint8_t sz(uint8_t v) { return (uint8_t)((v & (FS | FY | FX)) | (v ? 0 : FZ)); }

static uint8_t parity(uint8_t v)
{
    v ^= v >> 4;
    v ^= v >> 2;
    v ^= v >> 1;
    return (v & 1) ? 0 : FP;
}

static uint8_t add8(z80_cpu *z, uint8_t a, uint8_t b, int carry)
{
    const unsigned sum = a + b + carry;
    const uint8_t v = (uint8_t)sum;
    F = (uint8_t)(sz(v) | ((a ^ b ^ v) & FH) | (((a ^ v) & (b ^ v) & 0x80) >> 5) | (sum >> 8 & FC));
    return v;
}

static uint8_t sub8(z80_cpu *z, uint8_t a, uint8_t b, int carry)
{
    const unsigned difference = a - b - carry;
    const uint8_t v = (uint8_t)difference;
    F = (uint8_t)(sz(v) | ((a ^ b ^ v) & FH) | (((a ^ b) & (a ^ v) & 0x80) >> 5) | FN | (difference >> 8 & FC));
    return v;
}

/* ADD ADC SUB SBC AND XOR OR CP on A */
static void alu(z80_cpu *z, int op, uint8_t value)
{
    switch (op)
    {
        case 0: A = add8(z, A, value, 0); break;
        case 1: A = add8(z, A, value, F & FC); break;
        case 2: A = sub8(z, A, value, 0); break;
        case 3: A = sub8(z, A, value, F & FC); break;
        case 4: A &= value; F = (uint8_t)(sz(A) | parity(A) | FH); break;
        case 5: A ^= value; F = (uint8_t)(sz(A) | parity(A)); break;
        case 6: A |= value; F = (uint8_t)(sz(A) | parity(A)); break;
        default:    /* CP: X and Y come from the value compared */
            sub8(z, A, value, 0);
            F = (uint8_t)((F & ~(FX | FY)) | (value & (FX | FY)));
            break;
    }
}

static uint8_t inc8(z80_cpu *z, uint8_t v)
{
    v++;
    F = (uint8_t)((F & FC) | sz(v) | ((v & 0x0f) ? 0 : FH) | (v == 0x80 ? FP : 0));
    return v;
}

static uint8_t dec8(z80_cpu *z, uint8_t v)
{
    v--;
    F = (uint8_t)((F & FC) | sz(v) | ((v & 0x0f) == 0x0f ? FH : 0) | (v == 0x7f ? FP : 0) | FN);
    return v;
}

/* RLC RRC RL RR SLA SRA SLL SRL */
static uint8_t rotate(z80_cpu *z, int op, uint8_t v)
{
    const int carry = F & FC;
    int out;
    switch (op)
    {
        case 0: out = v >> 7; v = (uint8_t)(v << 1 | out); break;
        case 1: out = v & 1;  v = (uint8_t)(v >> 1 | out << 7); break;
        case 2: out = v >> 7; v = (uint8_t)(v << 1 | carry); break;
        case 3: out = v & 1;  v = (uint8_t)(v >> 1 | carry << 7); break;
        case 4: out = v >> 7; v = (uint8_t)(v << 1); break;
        case 5: out = v & 1;  v = (uint8_t)(v >> 1 | (v & 0x80)); break;
        case 6: out = v >> 7; v = (uint8_t)(v << 1 | 1); break;
        default: out = v & 1; v >>= 1; break;
    }
    F = (uint8_t)(sz(v) | parity(v) | out);
    return v;
}

static void daa(z80_cpu *z)
{
    uint8_t fix = 0, carry = F & FC, v;
    if ((F & FH) || (A & 0x0f) > 9) fix = 0x06;
    if (carry || A > 0x99) { fix |= 0x60; carry = FC; }
    v = (uint8_t)((F & FN) ? A - fix : A + fix);
    F = (uint8_t)(sz(v) | parity(v) | (F & FN) | ((A ^ v) & FH) | carry);
    A = v;
}

static uint16_t add16(z80_cpu *z, uint16_t a, uint16_t b)
{
    const uint32_t sum = (uint32_t)a + b;
    F = (uint8_t)((F & (FS | FZ | FP)) | (sum >> 8 & (FX | FY)) | ((a ^ b ^ sum) >> 8 & FH) | (sum >> 16 & FC));
    return (uint16_t)sum;
}

static void adc16(z80_cpu *z, uint16_t b)
{
    const uint16_t a = pair(z, Z80_H);
    const uint32_t sum = (uint32_t)a + b + (F & FC);
    const uint16_t v = (uint16_t)sum;
    F = (uint8_t)((v >> 8 & (FS | FY | FX)) | (v ? 0 : FZ) | ((a ^ b ^ sum) >> 8 & FH) |
                  (((a ^ v) & (b ^ v) & 0x8000) >> 13) | (sum >> 16 & FC));
    set_pair(z, Z80_H, v);
}

static void sbc16(z80_cpu *z, uint16_t b)
{
    const uint16_t a = pair(z, Z80_H);
    const uint32_t difference = (uint32_t)a - b - (F & FC);
    const uint16_t v = (uint16_t)difference;
    F = (uint8_t)((v >> 8 & (FS | FY | FX)) | (v ? 0 : FZ) | ((a ^ b ^ difference) >> 8 & FH) |
                  (((a ^ b) & (a ^ v) & 0x8000) >> 13) | FN | (difference >> 16 & FC));
    set_pair(z, Z80_H, v);
}

/* NZ Z NC C PO PE P M */
static int condition(const z80_cpu *z, int y)
{
    static const uint8_t flag[4] = { FZ, FC, FP, FS };
    return !(F & flag[y >> 1]) == !(y & 1);
}

/* the address of a memory operand: HL, or IX/IY plus the displacement that follows */
static uint16_t operand(z80_cpu *z, const uint16_t *index, int *clocks)
{
    if (!index)
        return pair(z, Z80_H);
    *clocks += 8;
    return (uint16_t)(*index + (int8_t)fetch(z));
}

/* ---- CB: rotates, shifts and single bits ---- */

static int run_cb(z80_cpu *z, uint16_t *index)
{
    uint16_t at = 0;
    int clocks = 8;
    if (index)
        at = (uint16_t)(*index + (int8_t)fetch(z));

    const uint8_t op = fetch(z);
    const int x = op >> 6, y = op >> 3 & 7, n = op & 7;
    const int memory = index || n == 6;
    uint8_t v;

    if (memory)
    {
        if (!index) at = pair(z, Z80_H);
        v = z->read(at);
        clocks = index ? (x == 1 ? 16 : 19) : (x == 1 ? 12 : 15);    /* the prefix adds 4 */
    }
    else
        v = z->r[n];

    if (x == 1)    /* BIT */
    {
        const uint8_t bit = (uint8_t)(v & (1 << y));
        F = (uint8_t)((F & FC) | FH | (bit ? 0 : FZ | FP) | (bit & FS) | (v & (FX | FY)));
        return clocks;
    }
    if (x == 0) v = rotate(z, y, v);
    else if (x == 2) v &= (uint8_t)~(1 << y);
    else v |= (uint8_t)(1 << y);

    if (memory) z->write(at, v);
    if (n != 6) z->r[n] = v;    /* with IX/IY the register gets a copy too */
    return clocks;
}

/* ---- ED ---- */

static int block(z80_cpu *z, int y, int n)
{
    const int step = (y & 1) ? -1 : 1, repeat = y >= 6;
    uint16_t hl = pair(z, Z80_H), de = pair(z, Z80_D), bc = pair(z, Z80_B);
    int again = 0;

    if (n == 0)    /* LDI LDD LDIR LDDR */
    {
        const uint8_t v = z->read(hl);
        z->write(de, v);
        hl += step; de += step; bc--;
        F = (uint8_t)((F & (FS | FZ | FC)) | (bc ? FP : 0) | ((v + A) & FX) | (((v + A) << 4) & FY));
        set_pair(z, Z80_D, de);
        set_pair(z, Z80_B, bc);
        again = bc != 0;
    }
    else if (n == 1)    /* CPI CPD CPIR CPDR */
    {
        const uint8_t v = z->read(hl), carry = F & FC;
        const uint8_t result = sub8(z, A, v, 0);
        const uint8_t low = (uint8_t)(result - ((F & FH) ? 1 : 0));
        hl += step; bc--;
        F = (uint8_t)((F & (FS | FZ | FH)) | FN | carry | (bc ? FP : 0) | (low & FX) | ((low << 4) & FY));
        set_pair(z, Z80_B, bc);
        again = bc != 0 && result != 0;
    }
    else if (n == 2)    /* INI IND INIR INDR */
    {
        z->write(hl, z->in(C));
        hl += step; B--;
        F = (uint8_t)(sz(B) | FN);
        again = B != 0;
    }
    else    /* OUTI OUTD OTIR OTDR */
    {
        const uint8_t v = z->read(hl);
        B--;
        z->out(C, v);
        hl += step;
        F = (uint8_t)(sz(B) | FN);
        again = B != 0;
    }
    set_pair(z, Z80_H, hl);
    if (repeat && again)
    {
        z->pc -= 2;
        return 21;
    }
    return 16;
}

static int run_ed(z80_cpu *z)
{
    const uint8_t op = fetch(z);
    const int x = op >> 6, y = op >> 3 & 7, n = op & 7, p = y >> 1, q = y & 1;

    if (x == 2 && n <= 3 && y >= 4)
        return block(z, y, n);
    if (x != 1)
        return 8;    /* nothing */

    switch (n)
    {
        case 0:    /* IN r,(C) */
        {
            const uint8_t v = z->in(C);
            if (y != 6) z->r[y] = v;
            F = (uint8_t)((F & FC) | sz(v) | parity(v));
            return 12;
        }
        case 1:    /* OUT (C),r */
            z->out(C, y == 6 ? 0 : z->r[y]);
            return 12;
        case 2:
            if (q) adc16(z, rp(z, p, 0));
            else sbc16(z, rp(z, p, 0));
            return 15;
        case 3:
        {
            const uint16_t at = fetch16(z);
            if (q) set_rp(z, p, 0, read16(z, at));
            else write16(z, at, rp(z, p, 0));
            return 20;
        }
        case 4:    /* NEG */
            A = sub8(z, 0, A, 0);
            return 8;
        case 5:    /* RETN, RETI */
            z->iff1 = z->iff2;
            z->pc = pop(z);
            return 14;
        case 6:
            z->im = (y & 3) < 2 ? 0 : (uint8_t)((y & 3) - 1);
            return 8;
        default:
            switch (y)
            {
                case 0: z->i = A; return 9;
                case 1: z->refresh = A; return 9;
                case 2: case 3:
                    A = y == 2 ? z->i : z->refresh;
                    F = (uint8_t)((F & FC) | sz(A) | (z->iff2 ? FP : 0));
                    return 9;
                case 4: case 5:    /* RRD, RLD: digits move between A and (HL) */
                {
                    const uint16_t at = pair(z, Z80_H);
                    const uint8_t v = z->read(at);
                    if (y == 4)
                    {
                        z->write(at, (uint8_t)(A << 4 | v >> 4));
                        A = (uint8_t)((A & 0xf0) | (v & 0x0f));
                    }
                    else
                    {
                        z->write(at, (uint8_t)(v << 4 | (A & 0x0f)));
                        A = (uint8_t)((A & 0xf0) | v >> 4);
                    }
                    F = (uint8_t)((F & FC) | sz(A) | parity(A));
                    return 18;
                }
                default: return 8;
            }
    }
}

/* ---- the main table ---- */

static int run(z80_cpu *z, uint8_t op, uint16_t *index)
{
    const int x = op >> 6, y = op >> 3 & 7, n = op & 7, p = y >> 1, q = y & 1;
    int clocks = 4;

    if (x == 1)    /* LD r,r */
    {
        if (op == 0x76) { z->halted = 1; return 4; }
        if (n == 6) { clocks = 7; const uint16_t at = operand(z, index, &clocks); z->r[y] = z->read(at); }
        else if (y == 6) { clocks = 7; const uint16_t at = operand(z, index, &clocks); z->write(at, z->r[n]); }
        else set_reg(z, y, index, reg(z, n, index));
        return clocks;
    }
    if (x == 2)    /* arithmetic with a register */
    {
        if (n == 6) { clocks = 7; const uint16_t at = operand(z, index, &clocks); alu(z, y, z->read(at)); }
        else alu(z, y, reg(z, n, index));
        return clocks;
    }
    if (x == 0)
    {
        switch (n)
        {
            case 0:
                if (y == 0) return 4;
                if (y == 1)    /* EX AF,AF' */
                {
                    uint8_t t = A; A = z->alt[Z80_A]; z->alt[Z80_A] = t;
                    t = F; F = z->alt[Z80_F]; z->alt[Z80_F] = t;
                    return 4;
                }
                {
                    const int8_t move = (int8_t)fetch(z);
                    int go;
                    if (y == 2) go = --B != 0;
                    else go = y == 3 || condition(z, y - 4);
                    if (go) z->pc = (uint16_t)(z->pc + move);
                    if (y == 2) return go ? 13 : 8;
                    return go ? 12 : 7;
                }
            case 1:
                if (!q) { set_rp(z, p, index, fetch16(z)); return 10; }
                set_rp(z, 2, index, add16(z, rp(z, 2, index), rp(z, p, index)));
                return 11;
            case 2:
                if (p == 2)    /* LD (nn),HL and back */
                {
                    const uint16_t at = fetch16(z);
                    if (q) set_rp(z, 2, index, read16(z, at));
                    else write16(z, at, rp(z, 2, index));
                    return 16;
                }
                {
                    const uint16_t at = p == 3 ? fetch16(z) : pair(z, p * 2);
                    if (q) A = z->read(at);
                    else z->write(at, A);
                    return p == 3 ? 13 : 7;
                }
            case 3:
                set_rp(z, p, index, (uint16_t)(rp(z, p, index) + (q ? -1 : 1)));
                return 6;
            case 4:
            case 5:
                if (y == 6)
                {
                    clocks = 11;
                    const uint16_t at = operand(z, index, &clocks);
                    const uint8_t v = z->read(at);
                    z->write(at, n == 4 ? inc8(z, v) : dec8(z, v));
                }
                else
                {
                    const uint8_t v = reg(z, y, index);
                    set_reg(z, y, index, n == 4 ? inc8(z, v) : dec8(z, v));
                }
                return clocks;
            case 6:
                if (y == 6)
                {
                    clocks = 10;
                    const uint16_t at = operand(z, index, &clocks);
                    if (index) clocks -= 3;    /* the value is read while the address is added */
                    z->write(at, fetch(z));
                    return clocks;
                }
                set_reg(z, y, index, fetch(z));
                return 7;
            default:
                switch (y)
                {
                    case 0: case 1: case 2: case 3:    /* RLCA RRCA RLA RRA: S, Z and P stay */
                    {
                        const uint8_t keep = F & (FS | FZ | FP);
                        A = rotate(z, y, A);
                        F = (uint8_t)(keep | (F & FC) | (A & (FX | FY)));
                        break;
                    }
                    case 4: daa(z); break;
                    case 5: A = (uint8_t)~A; F = (uint8_t)((F & (FS | FZ | FP | FC)) | FH | FN | (A & (FX | FY))); break;
                    case 6: F = (uint8_t)((F & (FS | FZ | FP)) | FC | (A & (FX | FY))); break;
                    default: F = (uint8_t)((F & (FS | FZ | FP)) | ((F & FC) ? FH : FC) | (A & (FX | FY))); break;
                }
                return 4;
        }
    }

    switch (n)    /* x == 3 */
    {
        case 0:
            if (!condition(z, y)) return 5;
            z->pc = pop(z);
            return 11;
        case 1:
            if (!q)
            {
                const uint16_t v = pop(z);
                if (p == 3) { A = (uint8_t)(v >> 8); F = (uint8_t)v; }
                else set_rp(z, p, index, v);
                return 10;
            }
            if (p == 0) { z->pc = pop(z); return 10; }
            if (p == 1)    /* EXX */
            {
                for (int k = 0; k < 6; k++) { const uint8_t t = z->r[k]; z->r[k] = z->alt[k]; z->alt[k] = t; }
                return 4;
            }
            if (p == 2) { z->pc = rp(z, 2, index); return 4; }
            z->sp = rp(z, 2, index);
            return 6;
        case 2:
        {
            const uint16_t to = fetch16(z);
            if (condition(z, y)) z->pc = to;
            return 10;
        }
        case 3:
            switch (y)
            {
                case 0: z->pc = fetch16(z); return 10;
                case 2: z->out(fetch(z), A); return 11;
                case 3: A = z->in(fetch(z)); return 11;
                case 4:
                {
                    const uint16_t v = read16(z, z->sp);
                    write16(z, z->sp, rp(z, 2, index));
                    set_rp(z, 2, index, v);
                    return 19;
                }
                case 5:    /* EX DE,HL: never IX or IY */
                {
                    const uint16_t de = pair(z, Z80_D);
                    set_pair(z, Z80_D, pair(z, Z80_H));
                    set_pair(z, Z80_H, de);
                    return 4;
                }
                case 6: z->iff1 = z->iff2 = 0; return 4;
                case 7: z->iff1 = z->iff2 = 1; z->ei_wait = 1; return 4;
                default: return 4;    /* CB is handled before */
            }
        case 4:
        {
            const uint16_t to = fetch16(z);
            if (!condition(z, y)) return 10;
            push(z, z->pc);
            z->pc = to;
            return 17;
        }
        case 5:
            if (!q)
            {
                push(z, p == 3 ? (uint16_t)(A << 8 | F) : rp(z, p, index));
                return 11;
            }
            {
                const uint16_t to = fetch16(z);    /* CALL; the prefixes are handled before */
                push(z, z->pc);
                z->pc = to;
                return 17;
            }
        case 6:
            alu(z, y, fetch(z));
            return 7;
        default:
            push(z, z->pc);
            z->pc = (uint16_t)(y * 8);
            return 11;
    }
}

int z80_step(z80_cpu *z)
{
    uint16_t *index = 0;
    int extra = 0;
    uint8_t op;

    if (z->irq_line && z->iff1 && !z->ei_wait)
    {
        z->halted = 0;
        z->iff1 = z->iff2 = 0;
        push(z, z->pc);
        if (z->im == 2)
        {
            z->pc = read16(z, (uint16_t)(z->i << 8 | z->irq_data));
            return 19;
        }
        z->pc = z->im == 1 ? 0x38 : (uint16_t)(z->irq_data & 0x38);
        return 13;
    }
    z->ei_wait = 0;
    if (z->halted)
        return 4;

    op = fetch(z);
    z->refresh = (uint8_t)((z->refresh & 0x80) | ((z->refresh + 1) & 0x7f));
    while (op == 0xdd || op == 0xfd)    /* the last prefix counts */
    {
        index = op == 0xdd ? &z->ix : &z->iy;
        extra += 4;
        op = fetch(z);
    }
    if (op == 0xcb)
        return extra + run_cb(z, index);
    if (op == 0xed)
        return extra + run_ed(z);
    return extra + run(z, op, index);
}
