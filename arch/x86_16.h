#ifndef MASM_X86_16_H
#define MASM_X86_16_H

#include "../core.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


enum {
  X16_FIXED = 1,
  X16_INT,
  X16_MOV,
  X16_MOVI,
  X16_ALU,
  X16_ALUI,
  X16_INC,
  X16_DEC,
  X16_UN,
  X16_SHIFT,
  X16_PUSH,
  X16_POP,
  X16_BR,
  X16_BCC,
  X16_CALL,
  X16_MEM,
  X16_MEMI,
  X16_ST3,
  X16_SVC,
  X16_ERR
};

typedef struct {
  const char *mn;
  uint8_t oa, ob;
  uint8_t kind;
  uint8_t ext;
  uint8_t op;
} x16_form;

#define F(mn, oa, ob, k, e, o)                                                 \
  { mn, (uint8_t)(oa), (uint8_t)(ob), (uint8_t)(k), (uint8_t)(e), o }

static const x16_form x16_tab[] = {
    F("nop", OPERAND_NULL, OPERAND_NULL, X16_FIXED, 0x00, 0x90),
    F("hlt", OPERAND_NULL, OPERAND_NULL, X16_FIXED, 0x00, 0xF4),
    F("cli", OPERAND_NULL, OPERAND_NULL, X16_FIXED, 0x00, 0xFA),
    F("sti", OPERAND_NULL, OPERAND_NULL, X16_FIXED, 0x00, 0xFB),
    F("ret", OPERAND_NULL, OPERAND_NULL, X16_FIXED, 0x00, 0xC3),
    F("int", OPERAND_IMM, OPERAND_NULL, X16_INT, 0x00, 0xCD),

    F("mov", OPERAND_REGISTER, OPERAND_REGISTER, X16_MOV, 0x00, 0x89),
    F("mov", OPERAND_REGISTER, OPERAND_IMM, X16_MOVI, 0x00, 0xB8),
    F("mov", OPERAND_REGISTER, OPERAND_LABEL, X16_MOVI, 0x00, 0xB8),

    F("add", OPERAND_REGISTER, OPERAND_REGISTER, X16_ALU, 0x00, 0x01),
    F("add", OPERAND_REGISTER, OPERAND_IMM, X16_ALUI, 0x00, 0x81),
    F("sub", OPERAND_REGISTER, OPERAND_REGISTER, X16_ALU, 0x05, 0x29),
    F("sub", OPERAND_REGISTER, OPERAND_IMM, X16_ALUI, 0x05, 0x81),
    F("and", OPERAND_REGISTER, OPERAND_REGISTER, X16_ALU, 0x04, 0x21),
    F("and", OPERAND_REGISTER, OPERAND_IMM, X16_ALUI, 0x04, 0x81),
    F("or", OPERAND_REGISTER, OPERAND_REGISTER, X16_ALU, 0x01, 0x09),
    F("or", OPERAND_REGISTER, OPERAND_IMM, X16_ALUI, 0x01, 0x81),
    F("xor", OPERAND_REGISTER, OPERAND_REGISTER, X16_ALU, 0x06, 0x31),
    F("xor", OPERAND_REGISTER, OPERAND_IMM, X16_ALUI, 0x06, 0x81),
    F("cmp", OPERAND_REGISTER, OPERAND_REGISTER, X16_ALU, 0x07, 0x39),
    F("cmp", OPERAND_REGISTER, OPERAND_IMM, X16_ALUI, 0x07, 0x81),
    F("test", OPERAND_REGISTER, OPERAND_REGISTER, X16_ALU, 0x00, 0x85),
    F("test", OPERAND_REGISTER, OPERAND_IMM, X16_ALUI, 0x00, 0xF7),

    F("inc", OPERAND_REGISTER, OPERAND_NULL, X16_INC, 0x00, 0x40),
    F("dec", OPERAND_REGISTER, OPERAND_NULL, X16_DEC, 0x00, 0x48),
    F("neg", OPERAND_REGISTER, OPERAND_NULL, X16_UN, 0x03, 0xF7),
    F("not", OPERAND_REGISTER, OPERAND_NULL, X16_UN, 0x02, 0xF7),

    F("shl", OPERAND_REGISTER, OPERAND_IMM, X16_SHIFT, 0x04, 0xC1),
    F("shr", OPERAND_REGISTER, OPERAND_IMM, X16_SHIFT, 0x05, 0xC1),
    F("sar", OPERAND_REGISTER, OPERAND_IMM, X16_SHIFT, 0x07, 0xC1),

    F("push", OPERAND_REGISTER, OPERAND_NULL, X16_PUSH, 0x00, 0x50),
    F("pop", OPERAND_REGISTER, OPERAND_NULL, X16_POP, 0x00, 0x58),

    F("jmp", OPERAND_LABEL, OPERAND_NULL, X16_BR, 0x00, 0xE9),
    F("b", OPERAND_LABEL, OPERAND_NULL, X16_BR, 0x00, 0xE9),
    F("call", OPERAND_LABEL, OPERAND_NULL, X16_CALL, 0x00, 0xE8),

    F("je", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x04, 0x84),
    F("jz", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x04, 0x84),
    F("jne", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x05, 0x84),
    F("jnz", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x05, 0x84),
    F("jb", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x02, 0x84),
    F("jc", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x02, 0x84),
    F("jae", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x03, 0x84),
    F("jnc", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x03, 0x84),
    F("jbe", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x06, 0x84),
    F("ja", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x07, 0x84),
    F("js", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x08, 0x84),
    F("jns", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x09, 0x84),
    F("jl", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x0C, 0x84),
    F("jge", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x0D, 0x84),
    F("jle", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x0E, 0x84),
    F("jg", OPERAND_LABEL, OPERAND_NULL, X16_BCC, 0x0F, 0x84),

    F("lod", OPERAND_REGISTER, OPERAND_REGISTER, X16_MEM, 0x00, 0x8B),
    F("sto", OPERAND_REGISTER, OPERAND_REGISTER, X16_MEM, 0x00, 0x89),
    F("load", OPERAND_REGISTER, OPERAND_IMM, X16_MEMI, 0x00, 0x8B),
    F("str", OPERAND_REGISTER, OPERAND_IMM, X16_MEMI, 0x00, 0x89),
    F("lea", OPERAND_REGISTER, OPERAND_LABEL, X16_MOVI, 0x00, 0xB8),
    F("ldr", OPERAND_REGISTER, OPERAND_LABEL, X16_MOVI, 0x00, 0xB8),

    F("in", OPERAND_REGISTER, OPERAND_REGISTER, X16_FIXED, 0x00, 0xED),
    F("out", OPERAND_REGISTER, OPERAND_REGISTER, X16_FIXED, 0x00, 0xEF),

    F("swc", OPERAND_NULL, OPERAND_NULL, X16_SVC, 0x00, 0x00),
};

#undef F

static const uint8_t x16_regs[11] = {0, 7, 6, 2, 1, 5, 3, 4, 1, 4, 5};

static void x16_b(Context *c, uint8_t v) { ctx_text(c, &v, 1); }

static void x16_w16(Context *c, uint16_t v) {
  uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)};
  ctx_text(c, b, 2);
}

static int x16_match(uint8_t want, OPERAND got) {
  return want == (uint8_t)got;
}

static const x16_form *x16_find(const char *mn, OPERAND oa, OPERAND ob) {
  for (size_t i = 0; i < sizeof x16_tab / sizeof x16_tab[0]; i++) {
    const x16_form *f = &x16_tab[i];
    if (strcmp(f->mn, mn) != 0)
      continue;
    if (x16_match(f->oa, oa) && x16_match(f->ob, ob))
      return f;
  }
  return NULL;
}

static void x16_die(const char *mn) {
  masm_dief("x86_16", "no form for '%s' (real mode subset; "
                      "qword, string ops, mul/div need 32 bit mode)",
            mn);
}

static void x8616_swc(Context *c) {
  static const uint8_t gdt[40] = {
      0,    0,    0,    0,    0,    0,    0,    0,
      0xFF, 0xFF, 0,    0,    0,    0x9A, 0xCF, 0,
      0xFF, 0xFF, 0,    0,    0,    0x92, 0xCF, 0,
      0xFF, 0xFF, 0,    0,    0,    0xFA, 0xCF, 0,
      0xFF, 0xFF, 0,    0,    0,    0xF2, 0xCF, 0};
  const int GDT_OFF = 54;
  const int PM_OFF = 100;
  static const uint8_t pro[] = {
      0xE8, 0x00, 0x00, 0x58, 0x0E, 0x5B, 0xC1, 0xE3, 0x04, 0x03,
      0xD8, 0x81, 0xC3, (uint8_t)(GDT_OFF - 3), (uint8_t)((GDT_OFF - 3) >> 8),
      0x31, 0xF6, 0x8E, 0xDE, 0xC7, 0x47, 0x28, 0x27, 0x00, 0x66,
      0x89, 0x5F, 0x2A, 0x0F, 0x01, 0x57, 0x28, 0x66, 0x0F, 0x20,
      0xC0, 0x0C, 0x01, 0x66, 0x0F, 0x22, 0xC0, 0x66, 0x89, 0xD8,
      0x66, 0x05, (uint8_t)(PM_OFF - GDT_OFF), 0x00, 0x6A, 0x08, 0x66,
      0x50, 0x66, 0xCB};
  static const uint8_t pm[] = {0xB8, 0x10, 0x00, 0x00, 0x00, 0x8E, 0xD8, 0x8E,
                               0xC0, 0x8E, 0xD0, 0x8E, 0xE0, 0x8E, 0xE8};
  static const uint8_t gdtr[6] = {0};
  ctx_text(c, pro, sizeof pro);
  ctx_text(c, gdt, 40);
  ctx_text(c, gdtr, 6);
  ctx_text(c, pm, 15);
}

static void x8616_encode(Context *c, char *mnemonic, WIDTH width, OPERAND oa,
                         uint64_t ia, rel ra, OPERAND ob, uint64_t ib,
                         uint64_t ic, int nops) {
  if (mnemonic[0] == '.')
    return;
  const x16_form *f = x16_find(mnemonic, oa, ob);
  if (!f)
    x16_die(mnemonic);
  if (width == WIDTH_QWORD || width == WIDTH_DWORD)
    masm_dief("x86_16", "'%s': real mode is 16 bit; swc switches to 32 bit",
              mnemonic);
  uint8_t rd = x16_regs[ia & 15];
  uint8_t rs = x16_regs[ib & 15];
  int isb = width == WIDTH_BYTE;

  switch (f->kind) {
  case X16_FIXED:
    x16_b(c, f->op);
    break;
  case X16_INT:
    x16_b(c, 0xCD);
    x16_b(c, (uint8_t)ia);
    break;
  case X16_MOVI:
    if (isb) {
      x16_b(c, (uint8_t)(0xB0 + (rd & 7)));
      x16_b(c, (uint8_t)ib);
    } else {
      x16_b(c, (uint8_t)(0xB8 + (rd & 7)));
      x16_w16(c, (uint16_t)ib);
    }
    break;
  case X16_MOV:
    x16_b(c, f->op);
    x16_b(c, (uint8_t)((3 << 6) | (rs << 3) | rd));
    break;
  case X16_ALU:
    x16_b(c, f->op);
    x16_b(c, (uint8_t)((3 << 6) | (rs << 3) | rd));
    break;
  case X16_ALUI:
    x16_b(c, f->op);
    x16_b(c, (uint8_t)((3 << 6) | (f->ext << 3) | rd));
    x16_w16(c, (uint16_t)ib);
    break;
  case X16_INC:
  case X16_DEC:
    x16_b(c, (uint8_t)(f->op + rd));
    break;
  case X16_UN:
    x16_b(c, f->op);
    x16_b(c, (uint8_t)((3 << 6) | (f->ext << 3) | rd));
    break;
  case X16_SHIFT:
    x16_b(c, f->op);
    x16_b(c, (uint8_t)((3 << 6) | (f->ext << 3) | rd));
    x16_b(c, (uint8_t)ib);
    break;
  case X16_PUSH:
  case X16_POP:
    x16_b(c, (uint8_t)(f->op + rd));
    break;
  case X16_BR:
  case X16_CALL: {
    uint64_t start = B.text_len;
    uint16_t rel = 0;
    if (ra.section == SECTION_TEXT)
      rel = (uint16_t)(int32_t)((int64_t)ra.adrs - (int64_t)start - 3);
    else if (ra.section != SECTION_NULL)
      masm_dief("x86_16", "branch target must be a .text label ('%s')",
                mnemonic);
    x16_b(c, f->op);
    x16_w16(c, rel);
    break;
  }
  case X16_BCC: {
    uint64_t start = B.text_len;
    uint16_t rel = 0;
    if (ra.section == SECTION_TEXT)
      rel = (uint16_t)(int32_t)((int64_t)ra.adrs - (int64_t)start - 4);
    else if (ra.section != SECTION_NULL)
      masm_dief("x86_16", "branch target must be a .text label ('%s')",
                mnemonic);
    x16_b(c, 0x0F);
    x16_b(c, (uint8_t)(0x80 + f->ext));
    x16_w16(c, rel);
    break;
  }
  case X16_MEM: {
    int64_t off = nops == 3 ? (int64_t)ic : 0;
    x16_b(c, f->op);
    if (off == 0) {
      x16_b(c, (uint8_t)((0 << 6) | (rd << 3) | rs));
    } else if (off >= -128 && off <= 127) {
      x16_b(c, (uint8_t)((1 << 6) | (rd << 3) | rs));
      x16_b(c, (uint8_t)off);
    } else {
      x16_b(c, (uint8_t)((2 << 6) | (rd << 3) | rs));
      x16_w16(c, (uint16_t)(uint32_t)off);
    }
    break;
  }
  case X16_MEMI:
    x16_b(c, f->op);
    x16_b(c, (uint8_t)((0 << 6) | (rd << 3) | 5));
    x16_w16(c, (uint16_t)ib);
    break;
  case X16_SVC:
    x8616_swc(c);
    break;
  default:
    x16_die(mnemonic);
  }
}

#endif
