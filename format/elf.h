#ifndef MASM_ELF_H
#define MASM_ELF_H

#include "../core.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ET_REL     1

#define SHT_NULL     0
#define SHT_PROGBITS 1
#define SHT_SYMTAB   2
#define SHT_STRTAB   3
#define SHT_RELA     4
#define SHT_NOBITS   8
#define SHT_REL      9

#define SHF_WRITE    0x1
#define SHF_ALLOC    0x2
#define SHF_EXECINSTR 0x4
#define SHF_INFO_LINK 0x40

#define STB_LOCAL  0
#define STB_GLOBAL 1
#define STT_NOTYPE 0
#define STT_FUNC   2
#define STT_SECTION 3
#define STT_FILE   4
#define SHN_UNDEF  0
#define SHN_ABS    0xFFF1
#define EF_ARM_EABI_VER5 0x05000000


#define IDX_TEXT     1
#define IDX_RODATA   2
#define IDX_DATA     3
#define IDX_BSS      4
#define IDX_SYMTAB   5
#define IDX_STRTAB   6
#define IDX_SHSTRTAB 7
#define IDX_REL      8

static const rdesc elf_x64_rt[NREL] = {
    {0, 0},   {32, 2},  {0, 0},   {0, 0},   {0, 0},   {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc elf_x86_rt[NREL] = {
    {0, 0},   {32, 2},  {32, 1},  {0, 0},   {0, 0},   {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc elf_arm_rt[NREL] = {
    {0, 0},   {0, 0},   {32, 2},  {24, 29}, {24, 28}, {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc elf_a64_rt[NREL] = {
    {0, 0},   {0, 0},   {32, 258}, {26, 282}, {26, 283}, {19, 264},
    {21, 274},{0, 0},   {0, 0},    {0, 0},    {0, 0}};
static const rdesc elf_rv_rt[NREL] = {
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0},
    {0, 0},   {20, 26}, {12, 27}, {21, 17}, {13, 16}};



#define FMT_MACHINE(var, archstr, mach, rtab)                                 \
  do {                                                                        \
    static uint16_t var##_sz[NREL];                                           \
    static uint64_t var##_inf[NREL];                                          \
    for (int i = 0; i < NREL; i++) {                                          \
      var##_sz[i] = rtab[i].bits;                                             \
      var##_inf[i] = rtab[i].info;                                            \
    }                                                                         \
    format_machine_info_t var;                                                \
    var.name = archstr;                                                       \
    var.machine_info = (mach);                                                \
    var.relocation_size_arr = var##_sz;                                       \
    var.relocation_info_arr = var##_inf;                                      \
    arr_push(infos, var);                                                     \
  } while (0)
static uint8_t elf_str[8192];
static uint32_t elf_str_used;
static uint8_t elf_shstr[256];
static uint32_t elf_shstr_used;
static uint8_t *elf_sym;
static uint32_t elf_sym_used;
static uint32_t elf_nsym;
static uint8_t *elf_rel;
static uint32_t elf_rel_used;


static void elf_w8(FILE *o, uint32_t v) { fputc((int)(v & 0xFF), o); }
static void elf_w16(FILE *o, uint32_t v) {
  elf_w8(o, v);
  elf_w8(o, v >> 8);
}
static void elf_w32(FILE *o, uint32_t v) {
  elf_w16(o, v);
  elf_w16(o, v >> 16);
}
static void elf_w64(FILE *o, uint64_t v) {
  elf_w32(o, (uint32_t)v);
  elf_w32(o, (uint32_t)(v >> 32));
}

static void elf_wr(FILE *o, const void *p, size_t n) {
  if (n && fwrite(p, 1, n, o) != n) {
    fprintf(stderr, "masm: elf: write failed\n");
    exit(1);
  }
}

static void elf_pad(FILE *o, long to) {
  long p = ftell(o);
  while (p < to) {
    fputc(0, o);
    p++;
  }
}

static uint32_t elf_addstr(uint8_t *buf, uint32_t *used, uint32_t cap,
                           const char *s) {
  uint32_t off = *used;
  size_t n = strlen(s) + 1;
  if (off + n > cap) {
    fprintf(stderr, "masm: elf: string table full\n");
    exit(1);
  }
  memcpy(buf + off, s, n);
  *used += (uint32_t)n;
  return off;
}

static const char *elf_base(const char *p) {
  const char *s = p ? p : "source.s";
  for (const char *q = s; *q; q++)
    if (*q == '/')
      s = q + 1;
  return s;
}

static uint32_t elf_secsym(SECTION s) {
  switch (s) {
  case SECTION_TEXT:
    return 2;
  case SECTION_RODATA:
    return 3;
  case SECTION_DATA:
    return 4;
  case SECTION_BSS:
    return 5;
  default:
    return 0;
  }
}

static uint32_t elf_sym_index(Context *ctx, rel *r) {
  if (r->section != SECTION_NULL || !r->name)
    return elf_secsym(r->section);
  for (size_t i = 0; i < arr_len(B.syms); i++)
    if (B.syms[i].kind == SYM_EXTERN &&
        strcmp(B.syms[i].name, r->name) == 0)
      return (arr_len(B.syms) == 0 ? 7u : 6u) + (uint32_t)i;
  fprintf(stderr, "masm: elf: extern symbol '%s' not declared\n", r->name);
  exit(1);
}

static void elf_addsym64(uint32_t name, uint8_t info, uint16_t shndx,
                         uint64_t value) {
  uint8_t *b = elf_sym + elf_sym_used;
  memset(b, 0, 24);
  b[0] = (uint8_t)name;
  b[1] = (uint8_t)(name >> 8);
  b[2] = (uint8_t)(name >> 16);
  b[3] = (uint8_t)(name >> 24);
  b[4] = info;
  b[6] = (uint8_t)shndx;
  b[7] = (uint8_t)(shndx >> 8);
  for (int i = 0; i < 8; i++)
    b[8 + i] = (uint8_t)(value >> (8 * i));
  elf_sym_used += 24;
  elf_nsym++;
}

static void elf_addsym32(uint32_t name, uint8_t info, uint16_t shndx,
                         uint32_t value) {

  uint8_t *b = elf_sym + elf_sym_used;
  memset(b, 0, 16);
  b[0] = (uint8_t)name;
  b[1] = (uint8_t)(name >> 8);
  b[2] = (uint8_t)(name >> 16);
  b[3] = (uint8_t)(name >> 24);
  for (int i = 0; i < 4; i++)
    b[4 + i] = (uint8_t)(value >> (8 * i));
  b[12] = info;
  b[14] = (uint8_t)shndx;
  b[15] = (uint8_t)(shndx >> 8);
  elf_sym_used += 16;
  elf_nsym++;
}

static void elf_link(Context *ctx, char *output_file) {
  arch_module_t *ai = B.arch;
  format_module_t *fmod = safe_find_format(ctx->format_module_name);
  format_machine_info_t *fm = fmt_machine_info(fmod, ai->name);
  if (!fm) {
    fprintf(stderr, "masm: elf: arch not in registry\n");
    exit(1);
  }
      int c64 = strcmp(fmod->name, "elf64") == 0;
  int r32rela = strcmp(ai->name, "rv32gc") == 0;
  int rela = c64 || r32rela;
  unsigned elf_fl = strcmp(ai->name, "arm") == 0 ? 0x05000000u : 0u;
  long text_sz = (long)arr_len(ctx->text_arr);
  uint8_t *elf_text_p = ctx->text_arr;
  long ro_sz = (long)arr_len(ctx->rodata_arr);
  uint8_t *elf_ro_p = ctx->rodata_arr;
  long da_sz = (long)arr_len(ctx->data_arr);
  uint8_t *elf_da_p = ctx->data_arr;
  uint64_t bss_sz = ctx->bss_size;
  int nsyms = (int)arr_len(B.syms);
  int nrelocs = (int)arr_len(B.relocs);
  if (!c64 && bss_sz > 0xFFFFFFFFull) {
    fprintf(stderr, "masm: elf: bss too large for a 32 bit object\n");
    exit(1);
  }
  elf_str_used = 1;
  elf_shstr_used = 1;
  elf_sym_used = 0;
  elf_nsym = 0;
  elf_rel_used = 0;
  elf_str[0] = 0;
  elf_shstr[0] = 0;
  elf_sym = (uint8_t *)malloc((size_t)(nsyms + 16) * 24);
  elf_rel = (uint8_t *)malloc((size_t)(nrelocs + 1) * 24);
  if (!elf_sym || !elf_rel) {
    fprintf(stderr, "masm: elf: out of memory\n");
    exit(1);
  }
  elf_addstr(elf_shstr, &elf_shstr_used, sizeof elf_shstr, "");
  uint32_t n_text = elf_addstr(elf_shstr, &elf_shstr_used, sizeof elf_shstr, ".text");
  uint32_t n_ro = elf_addstr(elf_shstr, &elf_shstr_used, sizeof elf_shstr, ".rodata");
  uint32_t n_da = elf_addstr(elf_shstr, &elf_shstr_used, sizeof elf_shstr, ".data");
  uint32_t n_bss = elf_addstr(elf_shstr, &elf_shstr_used, sizeof elf_shstr, ".bss");
  uint32_t n_sym = elf_addstr(elf_shstr, &elf_shstr_used, sizeof elf_shstr, ".symtab");
  uint32_t n_str = elf_addstr(elf_shstr, &elf_shstr_used, sizeof elf_shstr, ".strtab");
  uint32_t n_shs = elf_addstr(elf_shstr, &elf_shstr_used, sizeof elf_shstr, ".shstrtab");
  uint32_t n_rel = elf_addstr(elf_shstr, &elf_shstr_used, sizeof elf_shstr,
                              rela ? ".rela.text" : ".rel.text");
  uint32_t s_file =
      elf_addstr(elf_str, &elf_str_used, sizeof elf_str, elf_base(ctx->inputFile));
  uint32_t s_start =
      nsyms ? 0
                 : elf_addstr(elf_str, &elf_str_used, sizeof elf_str, "_start");
  if (c64) {
    elf_addsym64(0, 0, 0, 0);
    elf_addsym64(s_file, (STB_LOCAL << 4) | STT_FILE, SHN_ABS, 0);
    elf_addsym64(0, (STB_LOCAL << 4) | STT_SECTION, IDX_TEXT, 0);
    elf_addsym64(0, (STB_LOCAL << 4) | STT_SECTION, IDX_RODATA, 0);
    elf_addsym64(0, (STB_LOCAL << 4) | STT_SECTION, IDX_DATA, 0);
    elf_addsym64(0, (STB_LOCAL << 4) | STT_SECTION, IDX_BSS, 0);
  } else {
    elf_addsym32(0, 0, 0, 0);
    elf_addsym32(s_file, (STB_LOCAL << 4) | STT_FILE, SHN_ABS, 0);
    elf_addsym32(0, (STB_LOCAL << 4) | STT_SECTION, IDX_TEXT, 0);
    elf_addsym32(0, (STB_LOCAL << 4) | STT_SECTION, IDX_RODATA, 0);
    elf_addsym32(0, (STB_LOCAL << 4) | STT_SECTION, IDX_DATA, 0);
    elf_addsym32(0, (STB_LOCAL << 4) | STT_SECTION, IDX_BSS, 0);
  }
  uint32_t first_global = elf_nsym;
  if (nsyms == 0) {
    uint64_t sval = B.has_start ? B.start_off : 0;
    if (c64)
      elf_addsym64(s_start, (STB_GLOBAL << 4) | STT_FUNC, IDX_TEXT, sval);
    else
      elf_addsym32(s_start, (STB_GLOBAL << 4) | STT_FUNC, IDX_TEXT,
                   (uint32_t)sval);
  }
  for (int i = 0; i < nsyms; i++) {
    sym *us = &B.syms[i];
    uint32_t sn = elf_addstr(elf_str, &elf_str_used, sizeof elf_str, us->name);
    if (us->kind == SYM_EXTERN) {
      if (c64)
        elf_addsym64(sn, (STB_GLOBAL << 4) | STT_NOTYPE, SHN_UNDEF, 0);
      else
        elf_addsym32(sn, (STB_GLOBAL << 4) | STT_NOTYPE, SHN_UNDEF, 0);
    } else {
      uint16_t shn = us->section == SECTION_TEXT ? IDX_TEXT
                     : us->section == SECTION_RODATA ? IDX_RODATA
                     : us->section == SECTION_DATA ? IDX_DATA : IDX_BSS;
      uint8_t info = (STB_GLOBAL << 4) |
                     (us->section == SECTION_TEXT ? STT_FUNC : STT_NOTYPE);
      if (c64)
        elf_addsym64(sn, info, shn, us->off);
      else
        elf_addsym32(sn, info, shn, (uint32_t)us->off);
    }
  }
  for (int i = 0; i < nrelocs; i++) {
    rel *r = &B.relocs[i];
    int type = (int)fm->relocation_info_arr[r->type];
    if (!fm->relocation_size_arr[r->type]) {
      fprintf(stderr, "masm: elf: reloc kind %u not supported on %s\n",
              (unsigned)r->type, ai->name);
      exit(1);
    }
    uint32_t sym = elf_sym_index(ctx, r);
    if (!c64 && r32rela) {
      uint8_t *b = elf_rel + elf_rel_used;
      uint32_t info = (sym << 8) | (uint32_t)type;
      b[0] = (uint8_t)r->adrs;
      b[1] = (uint8_t)(r->adrs >> 8);
      b[2] = (uint8_t)(r->adrs >> 16);
      b[3] = (uint8_t)(r->adrs >> 24);
      b[4] = (uint8_t)info;
      b[5] = (uint8_t)(info >> 8);
      b[6] = (uint8_t)(info >> 16);
      b[7] = (uint8_t)(info >> 24);
      b[8] = (uint8_t)r->addend;
      b[9] = (uint8_t)(r->addend >> 8);
      b[10] = (uint8_t)(r->addend >> 16);
      b[11] = (uint8_t)(r->addend >> 24);
      elf_rel_used += 12;
    } else if (!c64) {

      rel_embed_fm(ai->name, fm, ctx->text_arr, r);
      uint8_t *b = elf_rel + elf_rel_used;
      uint32_t info = (sym << 8) | (uint32_t)type;
      b[0] = (uint8_t)r->adrs;
      b[1] = (uint8_t)(r->adrs >> 8);
      b[2] = (uint8_t)(r->adrs >> 16);
      b[3] = (uint8_t)(r->adrs >> 24);
      b[4] = (uint8_t)info;
      b[5] = (uint8_t)(info >> 8);
      b[6] = (uint8_t)(info >> 16);
      b[7] = (uint8_t)(info >> 24);
      elf_rel_used += 8;
    } else {
      uint64_t info = ((uint64_t)sym << 32) | (uint64_t)type;
      uint64_t add = (uint64_t)r->addend;
      uint8_t *b = elf_rel + elf_rel_used;
      for (int k = 0; k < 8; k++) {
        b[k] = (uint8_t)(r->adrs >> (8 * k));
        b[8 + k] = (uint8_t)(info >> (8 * k));
        b[16 + k] = (uint8_t)(add >> (8 * k));
      }
      elf_rel_used += 24;
    }
  }
  int has_rel = elf_rel_used > 0;
  int nsh = has_rel ? 9 : 8;
  uint32_t align = c64 ? 8 : 4;
  uint64_t off = c64 ? 64 : 52;
  uint64_t text_off = off;
  off += (uint64_t)text_sz;
  uint64_t ro_off = off;
  off += (uint64_t)ro_sz;
  uint64_t da_off = off;
  off += (uint64_t)da_sz;
  uint64_t bss_off = off;
  off = (off + align - 1) & ~(uint64_t)(align - 1);
  uint64_t sym_off = off;
  off += elf_sym_used;
  uint64_t str_off = off;
  off += elf_str_used;
  uint64_t shs_off = off;
  off += elf_shstr_used;
  uint64_t rel_off = 0;
  if (has_rel) {
    off = (off + align - 1) & ~(uint64_t)(align - 1);
    rel_off = off;
    off += elf_rel_used;
  }
  off = (off + align - 1) & ~(uint64_t)(align - 1);
  uint64_t shoff = off;
  FILE *o = fopen(output_file, "wb");
  if (!o) {
    fprintf(stderr, "masm: cannot write %s\n", output_file);
    exit(1);
  }
  uint8_t ident[16] = {0x7F, 'E', 'L', 'F', c64 ? 2 : 1, 1, 1, 0};
  elf_wr(o, ident, 16);
  elf_w16(o, ET_REL);
  elf_w16(o, (uint32_t)fm->machine_info);
  elf_w32(o, 1);
  if (c64) {
    elf_w64(o, 0);
    elf_w64(o, 0);
    elf_w64(o, shoff);
    elf_w32(o, elf_fl);
    elf_w16(o, 64);
    elf_w16(o, 0);
    elf_w16(o, 0);
    elf_w16(o, 64);
    elf_w16(o, (uint32_t)nsh);
    elf_w16(o, IDX_SHSTRTAB);
  } else {
    elf_w32(o, 0);
    elf_w32(o, 0);
    elf_w32(o, (uint32_t)shoff);
    elf_w32(o, elf_fl);
    elf_w16(o, 52);
    elf_w16(o, 0);
    elf_w16(o, 0);
    elf_w16(o, 40);
    elf_w16(o, (uint32_t)nsh);
    elf_w16(o, IDX_SHSTRTAB);
  }
  elf_wr(o, elf_text_p ? elf_text_p : (uint8_t *)"", (size_t)text_sz);
  elf_wr(o, elf_ro_p ? elf_ro_p : (uint8_t *)"", (size_t)ro_sz);
  elf_wr(o, elf_da_p ? elf_da_p : (uint8_t *)"", (size_t)da_sz);
  elf_pad(o, (long)sym_off);
  elf_wr(o, elf_sym, elf_sym_used);
  elf_wr(o, elf_str, elf_str_used);
  elf_wr(o, elf_shstr, elf_shstr_used);
  if (has_rel) {
    elf_pad(o, (long)rel_off);
    elf_wr(o, elf_rel, elf_rel_used);
  }
  elf_pad(o, (long)shoff);

#define SHDR32(name, typ, flags, offset, size, link, info, ent, align)          \
  do {                                                                         \
    elf_w32(o, (uint32_t)(name));                                              \
    elf_w32(o, (uint32_t)(typ));                                               \
    elf_w32(o, (uint32_t)(flags));                                             \
    elf_w32(o, 0);                                                             \
    elf_w32(o, (uint32_t)(offset));                                            \
    elf_w32(o, (uint32_t)(size));                                              \
    elf_w32(o, (uint32_t)(link));                                              \
    elf_w32(o, (uint32_t)(info));                                              \
    elf_w32(o, (uint32_t)(align));                                             \
    elf_w32(o, (uint32_t)(ent));                                               \
  } while (0)
#define SHDR64(name, typ, flags, offset, size, link, info, ent, align)          \
  do {                                                                         \
    elf_w32(o, (uint32_t)(name));                                              \
    elf_w32(o, (uint32_t)(typ));                                               \
    elf_w64(o, (uint64_t)(flags));                                             \
    elf_w64(o, 0);                                                             \
    elf_w64(o, (uint64_t)(offset));                                            \
    elf_w64(o, (uint64_t)(size));                                              \
    elf_w32(o, (uint32_t)(link));                                              \
    elf_w32(o, (uint32_t)(info));                                              \
    elf_w64(o, (uint64_t)(align));                                             \
    elf_w64(o, (uint64_t)(ent));                                               \
  } while (0)
#define SHDR(name, typ, flags, offset, size, link, info, ent, align)            \
  do {                                                                         \
    if (c64)                                                                   \
      SHDR64(name, typ, flags, offset, size, link, info, ent, align);           \
    else                                                                       \
      SHDR32(name, typ, flags, offset, size, link, info, ent, align);           \
  } while (0)
  SHDR(0, SHT_NULL, 0, 0, 0, 0, 0, 0, 0);
  SHDR(n_text, SHT_PROGBITS, SHF_ALLOC | SHF_EXECINSTR, text_off,
       (uint64_t)text_sz, 0, 0, 0, c64 ? 16 : 4);
  SHDR(n_ro, SHT_PROGBITS, SHF_ALLOC, ro_off, (uint64_t)ro_sz, 0, 0, 0, 1);
  SHDR(n_da, SHT_PROGBITS, SHF_ALLOC | SHF_WRITE, da_off, (uint64_t)da_sz, 0, 0,
       0, 1);
  SHDR(n_bss, SHT_NOBITS, SHF_ALLOC | SHF_WRITE, bss_off, bss_sz, 0, 0, 0,
       c64 ? 16 : 4);
  SHDR(n_sym, SHT_SYMTAB, 0, sym_off, elf_sym_used, IDX_STRTAB, first_global,
       c64 ? 24 : 16, c64 ? 8 : 4);
  SHDR(n_str, SHT_STRTAB, 0, str_off, elf_str_used, 0, 0, 0, 1);
  SHDR(n_shs, SHT_STRTAB, 0, shs_off, elf_shstr_used, 0, 0, 0, 1);
  if (has_rel)
    SHDR(n_rel, rela ? SHT_RELA : SHT_REL, SHF_INFO_LINK, rel_off,
         elf_rel_used, IDX_SYMTAB, IDX_TEXT, c64 ? 24 : (r32rela ? 12 : 8),
         c64 ? 8 : 4);
#undef SHDR
#undef SHDR32
#undef SHDR64

  fclose(o);
  free(elf_sym);
  free(elf_rel);
  fprintf(stderr, "[+] elf%s: wrote %s (%ld text, %ld rodata, %d relocs)\n",
          c64 ? "64" : "32", output_file, text_sz, ro_sz, nrelocs);
}

static format_machine_info_t *elf64_infos = NULL;
static format_machine_info_t *elf32_infos = NULL;

static void elf_register(void) __attribute__((constructor));
static void elf_register(void) {
  {
    format_machine_info_t *infos = NULL;
    FMT_MACHINE(e1, "x86_64", 62, elf_x64_rt);
    FMT_MACHINE(e2, "arm64", 183, elf_a64_rt);
    FMT_MACHINE(e3, "rv64gc", 243, elf_rv_rt);
    static format_module_t m64;
    m64.name = "elf64";
    m64.format_machine_info_arr = infos;
    register_format_module(&m64, elf_link);
  }
  {
    format_machine_info_t *infos = NULL;
    FMT_MACHINE(e4, "x86", 3, elf_x86_rt);
    FMT_MACHINE(e5, "arm", 40, elf_arm_rt);
    FMT_MACHINE(e6, "rv32gc", 243, elf_rv_rt);
    static format_module_t m32;
    m32.name = "elf32";
    m32.format_machine_info_arr = infos;
    register_format_module(&m32, elf_link);
  }
}

#endif
