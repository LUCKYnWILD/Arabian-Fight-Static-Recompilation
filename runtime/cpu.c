/**
 *    Name:        cpu.c (from segasonic-port's v60.c, changed for Arabian Fight)
 *    Description: V60 runtime for the generated code: processor status, the frame loop and its
 *                 interrupts, calls through computed addresses and the multi-step instructions
 *    Version:     0.1.0
 *    Created:     11-10-2026
 *    Modified:    11-10-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    Behavior follows MAME's V60 core (src/devices/cpu/v60/v60.cpp, op12.hxx, op7a.hxx;
 *    Farfetch'd, R. Belmont) and the frame timing of tools/reference/s32ref.cpp.
 */
#include "v60/cpu.h"
#include "v60/ops.h"
#include "boot.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

v60_cpu cpu;

/* ---- processor status word (v60ReadPSW / v60WritePSW / v60_update_psw_for_exception) ---- */

static void save_stack(void)
{
	if (cpu.psw & V60_PSW_IS)
		cpu.reg[V60_ISP] = cpu.reg[V60_SP];
	else
		cpu.reg[V60_L0SP + ((cpu.psw >> 24) & 3)] = cpu.reg[V60_SP];
}

static void reload_stack(void)
{
	if (cpu.psw & V60_PSW_IS)
		cpu.reg[V60_SP] = cpu.reg[V60_ISP];
	else
		cpu.reg[V60_SP] = cpu.reg[V60_L0SP + ((cpu.psw >> 24) & 3)];
}

uint32_t v60_read_psw(void)
{
	cpu.psw = (cpu.psw & 0xfffffff0u) | cpu.z | (cpu.s << 1) | (cpu.ov << 2) | (cpu.cy << 3);
	return cpu.psw;
}

void v60_write_psw(uint32_t value)
{
	/* switching between the interrupt stack and a level stack, or between levels, swaps SP */
	const bool switch_stack = ((value ^ cpu.psw) & V60_PSW_IS)
		|| (!(cpu.psw & V60_PSW_IS) && ((value ^ cpu.psw) & 0x03000000u));

	if (switch_stack)
		save_stack();
	cpu.psw = value;
	cpu.z = value & 1;
	cpu.s = (value >> 1) & 1;
	cpu.ov = (value >> 2) & 1;
	cpu.cy = (value >> 3) & 1;
	if (switch_stack)
		reload_stack();
}

void v60_load_privileged(uint32_t number, uint32_t value)
{
	/* LDPR: privileged registers 0-28 live at 36-64; MAME stops on anything else */
	if (number > 28)
	{
		boot_stop("LDPR to privileged register %u (frame %llu)", number, (unsigned long long)cpu.frame);
	}
	cpu.reg[36 + number] = value;
}

static uint32_t enter_exception(bool interrupt, uint32_t level)
{
	const uint32_t old_psw = v60_read_psw();
	uint32_t psw = old_psw;

	psw &= ~(3u << 24);
	psw |= level << 24;
	psw &= ~((1u << 18) | (1u << 16) | (1u << 27) | (1u << 17) | (1u << 29));
	if (interrupt)
		psw |= V60_PSW_IS;
	psw |= 1u << 31;
	v60_write_psw(psw);
	return old_psw;
}

/* ---- interrupts: taken before an instruction; its handler returns with RETIS ---- */

int boot_interrupt(uint32_t resume)
{
	uint32_t vector, old_psw;

	if (!cpu.irq_line || !(cpu.psw & V60_PSW_IE))
		return 0;
	vector = s32_irq_acknowledge() + 0x40u;
	old_psw = enter_exception(true, 0);
	cpu.interrupts++;
	push32(old_psw);
	push32(resume);
	cpu.pc = mem_read32((cpu.reg[V60_SBR] & ~0xfffu) + vector * 4);
	return 1;
}

void v60_unknown_jump(uint32_t address, uint32_t from)
{
	if ((address & 0xffffff) == (from & 0xffffff))
		boot_stop("reached an untranslated instruction at %06X", address & 0xffffff);
	boot_missing(address & 0xffffff);
	boot_stop("no translated code at %06X (from %06X)", address & 0xffffff, from & 0xffffff);
}

/* MAME's opCMPSTRH without fill or stop */
void v60_compare_half(uint32_t first, uint32_t length1, uint32_t second, uint32_t length2)
{
	const uint32_t count = length1 < length2 ? length1 : length2;
	uint32_t i;

	cpu.z = 0;
	cpu.s = 0;
	for (i = 0; i < count; i++)
	{
		const uint16_t a = mem_read16(first + i * 2);
		const uint16_t b = mem_read16(second + i * 2);
		if (a != b)
		{
			cpu.s = a > b;
			break;
		}
	}
	cpu.reg[28] = length1 + i * 2;    /* as MAME has it */
	cpu.reg[27] = length2 + i * 2;
	if (i == count)
	{
		if (length1 > length2) cpu.s = 1;
		else if (length2 > length1) cpu.s = 0;
		else cpu.z = 1;
	}
}

/* ---- setup ---- */

void v60_reset(void)
{
	memset(&cpu, 0, sizeof(cpu));
	cpu.reg[V60_PIR] = 0x00006000;
	cpu.reg[V60_SBR] = 0;
	cpu.reg[V60_SYCW] = 0x00000070;
	cpu.reg[V60_TKCW] = 0x0000e000;
	cpu.reg[V60_PSW2] = 0x0000f002;
	cpu.psw = V60_PSW_IS;
	cpu.pc = 0xfffffff0u;
}

/* ---- DIVX / DIVUX: 64-bit dividend in a register pair or in memory ---- */

static uint64_t load_pair(int reg, uint32_t address)
{
	if (reg >= 0)
		return ((uint64_t)cpu.reg[(reg + 1) & 0x3f] << 32) | cpu.reg[reg];
	return mem_read64(address);
}

static void store_pair(int reg, uint32_t address, uint32_t low, uint32_t high)
{
	if (reg >= 0)
	{
		cpu.reg[reg] = low;
		cpu.reg[(reg + 1) & 0x3f] = high;
	}
	else
	{
		mem_write32(address, low);
		mem_write32(address + 4, high);
	}
}

void v60_divx(uint32_t divisor, int destination_register, uint32_t destination_address)
{
	const int64_t dividend = (int64_t)load_pair(destination_register, destination_address);
	const int32_t by = (int32_t)divisor;
	int32_t quotient;
	int32_t remainder;

	if (by == 0)
	{
		boot_stop("V60 division by zero (frame %llu)", (unsigned long long)cpu.frame);
	}
	quotient = (int32_t)(dividend / by);
	remainder = (int32_t)(dividend % by);
	cpu.s = ((uint32_t)quotient >> 31) & 1;
	cpu.z = quotient == 0;
	store_pair(destination_register, destination_address, (uint32_t)quotient, (uint32_t)remainder);
}

void v60_divux(uint32_t divisor, int destination_register, uint32_t destination_address)
{
	const uint64_t dividend = load_pair(destination_register, destination_address);
	uint32_t quotient;
	uint32_t remainder;

	if (divisor == 0)
	{
		boot_stop("V60 division by zero (frame %llu)", (unsigned long long)cpu.frame);
	}
	quotient = (uint32_t)(dividend / divisor);
	remainder = (uint32_t)(dividend % divisor);
	cpu.s = (quotient >> 31) & 1;
	cpu.z = quotient == 0;
	store_pair(destination_register, destination_address, quotient, remainder);
}

/* ---- MOVCU / MOVCFU / MOVCD (op7a.hxx opMOVSTRUB/UH/DB/DH with bStop = 0); R26 is the fill value,
   R27 and R28 end up pointing past the last element moved ---- */

static uint32_t read_element(uint32_t address, int size)
{
	return size == 1 ? mem_read8(address) : mem_read16(address);
}

static void write_element(uint32_t address, uint32_t value, int size)
{
	if (size == 1)
		mem_write8(address, (uint8_t)value);
	else
		mem_write16(address, (uint16_t)value);
}

void v60_move_string(uint32_t source, uint32_t source_length, uint32_t dest, uint32_t dest_length,
                     int element_size, bool fill, bool downward)
{
	const uint32_t count = source_length < dest_length ? source_length : dest_length;
	const uint32_t step = (uint32_t)element_size;
	uint32_t i;

	if (!downward)
	{
		for (i = 0; i < count; i++)
			write_element(dest + i * step, read_element(source + i * step, element_size), element_size);
		cpu.reg[28] = source + i * step;
		cpu.reg[27] = dest + i * step;
		if (fill && source_length < dest_length)
		{
			for (; i < dest_length; i++)
				write_element(dest + i * step, cpu.reg[26], element_size);
			cpu.reg[27] = dest + i * step;
		}
		return;
	}

	for (i = 0; i < count; i++)
		write_element(dest + (count - i - 1) * step, read_element(source + (count - i - 1) * step, element_size), element_size);
	cpu.reg[28] = source + (source_length - i - 1) * step;
	cpu.reg[27] = dest + (dest_length - i - 1) * step;
	if (fill && source_length < dest_length)
	{
		/* MAME's byte and halfword versions differ here; the byte one offsets by the copied count */
		for (; i < dest_length; i++)
		{
			if (element_size == 1)
				write_element(dest + count + (dest_length - i - 1), cpu.reg[26], 1);
			else
				write_element(dest + (dest_length - i - 1) * step, cpu.reg[26], 2);
		}
		cpu.reg[27] = dest + (dest_length - i - 1) * step;
	}
}

/* ---- MOVBSD / MOVBSU (op7a.hxx): bit strings; offsets are already split into byte address + bit ---- */

void v60_move_bits_down(uint32_t source, uint32_t source_offset, uint32_t dest, uint32_t dest_offset, uint32_t length)
{
	uint8_t source_data;
	uint8_t dest_data;

	source_offset += length - 1;
	dest_offset += length - 1;
	source += source_offset / 8;
	dest += dest_offset / 8;
	source_offset &= 7;
	dest_offset &= 7;
	source_data = mem_read8(source);
	dest_data = mem_read8(dest);
	for (uint32_t i = 0; i < length; i++)
	{
		cpu.reg[28] = source;
		cpu.reg[27] = dest;
		dest_data &= (uint8_t)~(1u << dest_offset);
		dest_data |= (uint8_t)(((source_data >> source_offset) & 1) << dest_offset);
		if (source_offset == 0)
		{
			source_offset = 8;
			source--;
			source_data = mem_read8(source);
		}
		if (dest_offset == 0)
		{
			mem_write8(dest, dest_data);
			dest_offset = 8;
			dest--;
			dest_data = mem_read8(dest);
		}
		source_offset--;
		dest_offset--;
	}
	if (dest_offset != 7)
		mem_write8(dest, dest_data);
}

void v60_move_bits_up(uint32_t source, uint32_t source_offset, uint32_t dest, uint32_t dest_offset, uint32_t length)
{
	uint8_t source_data;
	uint8_t dest_data;

	source += source_offset / 8;
	dest += dest_offset / 8;
	source_offset &= 7;
	dest_offset &= 7;
	source_data = mem_read8(source);
	dest_data = mem_read8(dest);
	for (uint32_t i = 0; i < length; i++)
	{
		cpu.reg[28] = source;
		cpu.reg[27] = dest;
		dest_data &= (uint8_t)~(1u << dest_offset);
		dest_data |= (uint8_t)(((source_data >> source_offset) & 1) << dest_offset);
		source_offset++;
		dest_offset++;
		if (source_offset == 8)
		{
			source_offset = 0;
			source++;
			source_data = mem_read8(source);
		}
		if (dest_offset == 8)
		{
			mem_write8(dest, dest_data);
			dest_offset = 0;
			dest++;
			dest_data = mem_read8(dest);
		}
	}
	if (dest_offset != 0)
		mem_write8(dest, dest_data);
}
