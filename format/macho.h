#ifndef MASM_MACHO_H
#define MASM_MACHO_H

#include "../core.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MH_OBJECT_      0x1
#define MH_MAGIC_64_    0xfeedfacfu
#define LC_SEGMENT_64_  0x19
#define LC_SYMTAB_      0x2
#define S_ZEROFILL_     0x1
#define S_TEXT_FLAGS_   0x80000400u

static const rdesc macho_x64_rt[NREL] = {
    {0, 0},   {32, 1},  {0, 0},   {0, 0},   {0, 0},   {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc macho_a64_rt[NREL] = {
    {0, 0},   {0, 0},   {32, 0},   {26, 2},   {26, 2},   {19, 2},
    {0, 0},   {0, 0},   {0, 0},    {0, 0},    {0, 0}};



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
static uint8_t mo_reloc[8 * 8192];
static uint8_t mo_sym[16 * 1024];
static uint8_t mo_str[8192];

static uint32_t mo_reloc_used;
static uint32_t mo_sym_used;
static uint32_t mo_nsym;
static uint32_t mo_str_used;

static void mo_w8(FILE *o, uint32_t v) { fputc((int)(v & 0xFF), o); }
static void mo_w32(FILE *o, uint32_t v) {
  mo_w8(o, v);
  mo_w8(o, v >> 8);
  mo_w8(o, v >> 16);
  mo_w8(o, v >> 24);
}
static void mo_w64(FILE *o, uint64_t v) {
  mo_w32(o, (uint32_t)v);
  mo_w32(o, (uint32_t)(v >> 32));
}

static void mo_wr(FILE *o, const void *p, size_t n) {
  if (n && fwrite(p, 1, n, o) != n) {
    fprintf(stderr, "masm: macho: write failed\n");
    exit(1);
  }
}

static uint32_t mo_addstr(const char *s) {
  uint32_t off = mo_str_used;
  size_t n = strlen(s) + 1;
  if (off + n > sizeof mo_str) {
    fprintf(stderr, "masm: macho: string table full\n");
    exit(1);
  }
  memcpy(mo_str + off, s, n);
  mo_str_used += (uint32_t)n;
  return off;
}

static void mo_addsym(uint32_t strx, uint8_t type, uint8_t sect,
                      uint64_t value) {
  uint8_t *b = mo_sym + mo_sym_used;
  memset(b, 0, 16);
  b[0] = (uint8_t)strx;
  b[1] = (uint8_t)(strx >> 8);
  b[2] = (uint8_t)(strx >> 16);
  b[3] = (uint8_t)(strx >> 24);
  b[4] = type;
  b[5] = sect;
  for (int i = 0; i < 8; i++)
    b[8 + i] = (uint8_t)(value >> (8 * i));
  mo_sym_used += 16;
  mo_nsym++;
}

static uint32_t mo_secsym(SECTION s) {
  switch (s) {
  case SECTION_TEXT:
    return 0;
  case SECTION_RODATA:
    return 1;
  case SECTION_DATA:
    return 2;
  case SECTION_BSS:
    return 3;
  default:
    return 0;
  }
}

static void mo_section(FILE *o, const char *seg, const char *sect,
                       uint64_t size, uint32_t offset, uint32_t align,
                       uint32_t flags, uint32_t reloff, uint32_t nreloc) {
  char nm[17];
  memset(nm, 0, sizeof nm);
  snprintf(nm, sizeof nm, "%s", sect);
  mo_wr(o, nm, 16);
  memset(nm, 0, sizeof nm);
  snprintf(nm, sizeof nm, "%s", seg);
  mo_wr(o, nm, 16);
  mo_w64(o, 0);
  mo_w64(o, size);
  mo_w32(o, offset);
  mo_w32(o, align);
  mo_w32(o, reloff);
  mo_w32(o, nreloc);
  mo_w32(o, flags);
  mo_w32(o, 0);
  mo_w32(o, 0);
  mo_w32(o, 0);
}

static void macho_link(Context *ctx, char *output_file) {
  arch_module_t *ai = B.arch;
  format_module_t *fmod = safe_find_format(ctx->format_module_name);
  format_machine_info_t *fm = fmt_machine_info(fmod, ai->name);
  if (!fm) {
    fprintf(stderr, "masm: macho: arch not in registry\n");
    exit(1);
  }

  long text_sz = (long)arr_len(ctx->text_arr);
  uint8_t *mo_text_p = ctx->text_arr;
  long ro_sz = (long)arr_len(ctx->rodata_arr);
  uint8_t *mo_ro_p = ctx->rodata_arr;
  long da_sz = (long)arr_len(ctx->data_arr);
  uint8_t *mo_da_p = ctx->data_arr;
  uint64_t bss_sz = ctx->bss_size;
  int nsyms = (int)arr_len(B.syms);
  int nrelocs = (int)arr_len(B.relocs);

  mo_reloc_used = 0;
  mo_sym_used = 0;
  mo_nsym = 0;
  mo_str_used = 1;
  mo_str[0] = ' ';

  for (int i = 0; i < nrelocs; i++) {
    rel *r = &B.relocs[i];
    if (!fm->relocation_size_arr[r->type]) {
      fprintf(stderr,
              "masm: macho: reloc kind %u not supported on %s "
              "(label addressing needs page pair)\n",
              (unsigned)r->type, ai->name);
      exit(1);
    }
    rel_embed_fm(ai->name, fm, ctx->text_arr, r);
    uint32_t symnum;
    uint32_t is_ext = 0;
    if (r->section == SECTION_NULL && r->name) {
      is_ext = 1;
      symnum = 4;
      for (int k = 0; k < nsyms; k++)
        if (B.syms[k].kind == SYM_EXTERN &&
            strcmp(B.syms[k].name, r->name) == 0) {
          symnum = 4 + (uint32_t)k;
          break;
        }
    } else {
      symnum = mo_secsym(r->section);
    }
    uint32_t pcrel =
        (r->type == REL_ABS32 || r->type == RV_HI20 || r->type == RV_LO12)
            ? 0u
            : 1u;
    uint32_t info = symnum | (pcrel << 24) | (2u << 25) | (is_ext << 27) |
                    ((uint32_t)fm->relocation_info_arr[r->type] << 28);
    uint8_t *b = mo_reloc + mo_reloc_used;
    b[0] = (uint8_t)r->adrs;
    b[1] = (uint8_t)(r->adrs >> 8);
    b[2] = (uint8_t)(r->adrs >> 16);
    b[3] = (uint8_t)(r->adrs >> 24);
    b[4] = (uint8_t)info;
    b[5] = (uint8_t)(info >> 8);
    b[6] = (uint8_t)(info >> 16);
    b[7] = (uint8_t)(info >> 24);
    mo_reloc_used += 8;
  }

  mo_addsym(0, 0x0e, 1, 0);
  mo_addsym(0, 0x0e, 2, 0);
  mo_addsym(0, 0x0e, 3, 0);
  mo_addsym(0, 0x0e, 4, 0);
  uint32_t first_ext = mo_nsym;
  if (nsyms == 0)
    mo_addsym(mo_addstr("_main"), 0x0f, 1, 0);
  for (int i = 0; i < nsyms; i++) {
    sym *us = &B.syms[i];
    char full[80];
    if (us->name[0] == '_')
      snprintf(full, sizeof full, "%s", us->name);
    else
      snprintf(full, sizeof full, "_%s", us->name);
    uint32_t strx = mo_addstr(full);
    uint8_t sect = us->kind == SYM_EXTERN
                       ? 0
                       : (uint8_t)(us->section == SECTION_TEXT      ? 1
                                   : us->section == SECTION_RODATA ? 2
                                   : us->section == SECTION_DATA    ? 3
                                                                    : 4);
    uint64_t val = us->kind == SYM_EXTERN ? 0 : us->off;
    mo_addsym(strx, us->kind == SYM_EXTERN ? 0x01 : 0x0f, sect, val);
  }
  (void)first_ext;

  uint32_t ncmds = 3;
  uint32_t seg1_sz = 72 + 2 * 80;
  uint32_t seg2_sz = 72 + 2 * 80;
  uint32_t symtab_sz = 24;
  uint32_t hsize = 32;
  uint32_t cmdsz = seg1_sz + seg2_sz + symtab_sz;
  uint32_t text_off = hsize + cmdsz;
  uint32_t ro_off = text_off + (uint32_t)text_sz;
  uint32_t da_off = ro_off + (uint32_t)ro_sz;
  uint32_t reloc_off = da_off + (uint32_t)da_sz;
  uint32_t symoff = reloc_off + mo_reloc_used;
  uint32_t stroff = symoff + mo_sym_used;

  FILE *o = fopen(output_file, "wb");
  if (!o) {
    fprintf(stderr, "masm: cannot write %s\n", output_file);
    exit(1);
  }

  mo_w32(o, MH_MAGIC_64_);
  mo_w32(o, (uint32_t)fm->machine_info);
  mo_w32(o, 3);
  mo_w32(o, MH_OBJECT_);
  mo_w32(o, ncmds);
  mo_w32(o, cmdsz);
  mo_w32(o, 0);
  mo_w32(o, 0);

  mo_w32(o, LC_SEGMENT_64_);
  mo_w32(o, seg1_sz);
  char sg[17];
  memset(sg, 0, sizeof sg);
  snprintf(sg, sizeof sg, "%s", "__TEXT");
  mo_wr(o, sg, 16);
  mo_w64(o, 0);
  mo_w64(o, (uint64_t)text_sz + (uint64_t)ro_sz);
  mo_w64(o, text_off);
  mo_w64(o, (uint64_t)text_sz + (uint64_t)ro_sz);
  mo_w32(o, 5);
  mo_w32(o, 5);
  mo_w32(o, 2);
  mo_w32(o, 0);
  mo_section(o, "__TEXT", "__text", (uint64_t)text_sz, text_off, 16,
             S_TEXT_FLAGS_, reloc_off,
             nrelocs ? mo_reloc_used / 8 : 0);
  mo_section(o, "__TEXT", "__const", (uint64_t)ro_sz, ro_off, 1, 0, 0, 0);

  mo_w32(o, LC_SEGMENT_64_);
  mo_w32(o, seg2_sz);
  memset(sg, 0, sizeof sg);
  snprintf(sg, sizeof sg, "%s", "__DATA");
  mo_wr(o, sg, 16);
  mo_w64(o, 0);
  mo_w64(o, (uint64_t)da_sz + bss_sz);
  mo_w64(o, da_sz ? da_off : 0);
  mo_w64(o, (uint64_t)da_sz);
  mo_w32(o, 5);
  mo_w32(o, 3);
  mo_w32(o, 2);
  mo_w32(o, 0);
  mo_section(o, "__DATA", "__data", (uint64_t)da_sz, da_off, 1, 0, 0, 0);
  mo_section(o, "__DATA", "__bss", bss_sz, 0, 4, S_ZEROFILL_, 0, 0);

  mo_w32(o, LC_SYMTAB_);
  mo_w32(o, symtab_sz);
  mo_w32(o, symoff);
  mo_w32(o, mo_nsym);
  mo_w32(o, stroff);
  mo_w32(o, mo_str_used);

  mo_wr(o, mo_text_p ? mo_text_p : (uint8_t *)"", (size_t)text_sz);
  mo_wr(o, mo_ro_p ? mo_ro_p : (uint8_t *)"", (size_t)ro_sz);
  mo_wr(o, mo_da_p ? mo_da_p : (uint8_t *)"", (size_t)da_sz);
  mo_wr(o, mo_reloc, mo_reloc_used);
  mo_wr(o, mo_sym, mo_sym_used);
  mo_wr(o, mo_str, mo_str_used);

  fclose(o);
  fprintf(stderr, "[+] macho: wrote %s (%ld text, %ld const, %d relocs)\n",
          output_file, text_sz, ro_sz, nrelocs);
}


static void macho_register(void) __attribute__((constructor));
static void macho_register(void) {
  format_machine_info_t *infos = NULL;
  FMT_MACHINE(m1, "x86_64", 0x01000007, macho_x64_rt);
  FMT_MACHINE(m2, "arm64", 0x0100000C, macho_a64_rt);
  static format_module_t m;
  m.name = "macho";
  m.format_machine_info_arr = infos;
  register_format_module(&m, macho_link);
}

#endif
