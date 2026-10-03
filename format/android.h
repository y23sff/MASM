#ifndef MASM_ANDROID_H
#define MASM_ANDROID_H

#include "../core.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ANDROID_BASE 0x400000

static uint8_t and_sym[24 * 512];
static uint32_t and_sym_used;
static uint32_t and_nsym;
static uint8_t and_str[8192];
static uint32_t and_str_used;

static void and_w8(FILE *o, uint32_t v) { fputc((int)(v & 0xFF), o); }
static void and_w16(FILE *o, uint32_t v) {
  and_w8(o, v);
  and_w8(o, v >> 8);
}
static void and_w32(FILE *o, uint32_t v) {
  and_w16(o, v);
  and_w16(o, v >> 16);
}

static uint32_t and_addstr(const char *s) {
  uint32_t off = and_str_used;
  size_t n = strlen(s) + 1;
  if (off + n > sizeof and_str) {
    fprintf(stderr, "masm: android: string table full\n");
    exit(1);
  }
  memcpy(and_str + off, s, n);
  and_str_used += (uint32_t)n;
  return off;
}

static void and_addsym(uint32_t name, uint8_t info, uint16_t shndx,
                       uint32_t value) {
  uint8_t *b = and_sym + and_sym_used;
  memset(b, 0, 16);
  b[0] = (uint8_t)name;
  b[1] = (uint8_t)(name >> 8);
  b[2] = (uint8_t)(name >> 16);
  b[3] = (uint8_t)(name >> 24);
  b[4] = info;
  b[6] = (uint8_t)shndx;
  b[7] = (uint8_t)(shndx >> 8);
  b[8] = (uint8_t)value;
  b[9] = (uint8_t)(value >> 8);
  b[10] = (uint8_t)(value >> 16);
  b[11] = (uint8_t)(value >> 24);
  and_sym_used += 16;
  and_nsym++;
}

static uint32_t and_secsym(SECTION s) {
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

static void and_ph(FILE *o, int c64, uint32_t type, uint32_t flags,
                    uint64_t off, uint64_t va, uint64_t fsz, uint64_t msz) {
  if (c64) {
    and_w32(o, type);
    and_w32(o, flags);
    fwrite(&(uint64_t){off}, 8, 1, o);
    fwrite(&(uint64_t){va}, 8, 1, o);
    fwrite(&(uint64_t){va}, 8, 1, o);
    fwrite(&(uint64_t){fsz}, 8, 1, o);
    fwrite(&(uint64_t){msz}, 8, 1, o);
    fwrite(&(uint64_t){0x1000}, 8, 1, o);
  } else {
    and_w32(o, type);
    and_w32(o, (uint32_t)off);
    and_w32(o, (uint32_t)va);
    and_w32(o, (uint32_t)va);
    and_w32(o, (uint32_t)fsz);
    and_w32(o, (uint32_t)msz);
    and_w32(o, flags);
    and_w32(o, 0x1000);
  }
}

static void android_link(Context *ctx, char *output_file) {
  const char *arch = B.arch ? B.arch->name : "x86_64";
  format_module_t *fmod = safe_find_format(ctx->format_module_name);
  format_machine_info_t *fm = fmt_machine_info(fmod, arch);
  if (!fm) {
    fprintf(stderr, "masm: android: arch '%s' not in android registry "
                    "(arm, arm64, x86, x86_64)\n",
            arch);
    exit(1);
  }
  int e_machine = (int)fm->machine_info;
  int c64 = strcmp(arch, "arm64") == 0 || strcmp(arch, "x86_64") == 0;
  int phentsize = c64 ? 56 : 32;
  uint32_t ehdr_sz = c64 ? 64 : 52;

  uint64_t text_sz = arr_len(ctx->text_arr);
  uint64_t ro_sz = arr_len(ctx->rodata_arr);
  uint64_t da_sz = arr_len(ctx->data_arr);
  uint64_t bss_sz = ctx->bss_size;

  uint64_t seg_align = 0x1000;
  uint64_t base = ANDROID_BASE;
  uint64_t text_va = base;
  uint64_t text_off = ehdr_sz + 5 * phentsize;
  uint64_t ro_va = (text_va + ((text_sz + 0xFFF) & ~(uint64_t)0xFFF));
  uint64_t ro_off = (text_off + ((text_sz + 0xFFF) & ~(uint64_t)0xFFF));
  uint64_t da_va = (ro_va + ((ro_sz + 0xFFF) & ~(uint64_t)0xFFF));
  uint64_t da_off = (ro_off + ((ro_sz + 0xFFF) & ~(uint64_t)0xFFF));
  uint64_t bss_va = (da_va + ((da_sz + 0xFFF) & ~(uint64_t)0xFFF));
  uint64_t dyn_va = bss_va + seg_align;
  uint64_t dyn_off = da_off + da_sz;
  uint64_t sym_off = dyn_off + (c64 ? 32 : 16);
  uint64_t str_off = sym_off;
  uint64_t dyn_size = c64 ? 32 : 16;

  and_sym_used = 0;
  and_nsym = 0;
  and_str_used = 1;

  and_addsym(0, 0, 0, 0);
  and_addsym(0, (0 << 4) | 4, 0xFFF1, 0);
  and_addsym(0, (0 << 4) | 3, 1, 0);
  and_addsym(0, (0 << 4) | 3, 2, 0);
  and_addsym(0, (0 << 4) | 3, 3, 0);
  and_addsym(0, (0 << 4) | 3, 4, 0);
  and_addsym(and_addstr("main"), (1 << 4) | 2, 1,
             (uint32_t)(B.has_start ? B.start_off : 0));
  for (uint32_t k = 0; k < (uint32_t)arr_len(B.syms); k++) {
    sym *us = &B.syms[k];
    uint32_t sn = and_addstr(us->name);
    if (us->kind == SYM_EXTERN) {
      and_addsym(sn, (1 << 4) | 0, 0, 0);
    } else {
      uint32_t shn = us->section == SECTION_TEXT      ? 1
                     : us->section == SECTION_RODATA ? 2
                     : us->section == SECTION_DATA    ? 3
                                                     : 4;
      uint32_t val = (uint32_t)us->off;
      if (us->section == SECTION_RODATA)
        val += (uint32_t)ro_va;
      else if (us->section == SECTION_DATA)
        val += (uint32_t)da_va;
      else if (us->section == SECTION_BSS)
        val += (uint32_t)bss_va;
      and_addsym(sn, (1 << 4) | 2, shn, val);
    }
  }
  uint64_t symtab_bytes = and_sym_used;
  str_off = sym_off + symtab_bytes;

  FILE *o = fopen(output_file, "wb");
  if (!o) {
    fprintf(stderr, "masm: cannot write %s\n", output_file);
    exit(1);
  }

  uint8_t ident[16] = {0x7F, 'E', 'L', 'F', c64 ? 2 : 1, 1, 1, 0};
  fwrite(ident, 1, 16, o);
  and_w16(o, 2);
  and_w16(o, (uint32_t)e_machine);
  and_w32(o, 1);
  uint64_t entry = base + (B.has_start ? B.start_off : 0);
  if (c64) {
    fwrite(&(uint64_t){entry}, 8, 1, o);
    fwrite(&(uint64_t){ehdr_sz}, 8, 1, o);
    fwrite(&(uint64_t){0}, 8, 1, o);
    and_w32(o, 0);
    and_w16(o, ehdr_sz);
    and_w16(o, (uint32_t)phentsize);
    and_w16(o, 5);
    and_w16(o, 64);
    and_w16(o, 0);
    and_w16(o, 0);
  } else {
    and_w32(o, (uint32_t)entry);
    and_w32(o, ehdr_sz);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w16(o, ehdr_sz);
    and_w16(o, (uint32_t)phentsize);
    and_w16(o, 5);
    and_w16(o, 40);
    and_w16(o, 0);
    and_w16(o, 0);
  }



  and_ph(o, c64, 1, 5, text_off, text_va, text_sz, text_sz);
  and_ph(o, c64, 1, 4, ro_off, ro_va, ro_sz, ro_sz);
  and_ph(o, c64, 1, 6, da_off, da_va, da_sz, da_sz);
  and_ph(o, c64, 1, 6, 0, bss_va, 0, bss_sz);
  and_ph(o, c64, 2, 6, dyn_off, dyn_va, dyn_size, dyn_size);

  long pad = (long)text_off - ftell(o);
  while (pad-- > 0)
    fputc(0, o);
  fwrite(ctx->text_arr, 1, (size_t)text_sz, o);
  pad = (long)ro_off - ftell(o);
  while (pad-- > 0)
    fputc(0, o);
  if (ro_sz)
    fwrite(ctx->rodata_arr, 1, (size_t)ro_sz, o);
  pad = (long)da_off - ftell(o);
  while (pad-- > 0)
    fputc(0, o);
  if (da_sz)
    fwrite(ctx->data_arr, 1, (size_t)da_sz, o);

  if (c64) {
    fwrite(&(uint64_t){4}, 8, 1, o);
    fwrite(&(uint64_t){sym_off}, 8, 1, o);
    fwrite(&(uint64_t){5}, 8, 1, o);
    fwrite(&(uint64_t){str_off}, 8, 1, o);
    fwrite(&(uint64_t){0}, 8, 1, o);
    fwrite(&(uint64_t){0}, 8, 1, o);
  } else {
    and_w32(o, 4);
    and_w32(o, (uint32_t)sym_off);
    and_w32(o, 5);
    and_w32(o, (uint32_t)str_off);
    and_w32(o, 0);
    and_w32(o, 0);
  }

  fwrite(and_sym, 1, and_sym_used, o);
  fwrite(and_str, 1, and_str_used, o);

  uint32_t shstr_off = (uint32_t)ftell(o);
  const char *shstr = "\0.shstrtab\0";
  fwrite(shstr, 1, 11, o);
  uint32_t shoff = (uint32_t)((ftell(o) + 3) & ~3L);
  while (ftell(o) < (long)shoff)
    fputc(0, o);

  if (c64) {
    fwrite(&(uint32_t){0}, 4, 1, o);
    fwrite(&(uint32_t){0}, 4, 1, o);
    fwrite(&(uint64_t){0}, 8, 1, o);
    fwrite(&(uint64_t){0}, 8, 1, o);
    fwrite(&(uint64_t){0}, 8, 1, o);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
    fwrite(&(uint32_t){1}, 4, 1, o);
    fwrite(&(uint32_t){1}, 4, 1, o);
    fwrite(&(uint64_t){shoff}, 8, 1, o);
    fwrite(&(uint64_t){0}, 8, 1, o);
    fwrite(&(uint64_t){11}, 8, 1, o);
    and_w32(o, 3);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
  } else {
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 1);
    and_w32(o, 1);
    and_w32(o, shoff);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 11);
    and_w32(o, 3);
    and_w32(o, 0);
    and_w32(o, 0);
    and_w32(o, 0);
  }

  fclose(o);
  fprintf(stderr, "[+] android: wrote %s (%llu text, entry 0x%llx, "
                  "static, adb push /data/local/tmp)\n",
          output_file, (unsigned long long)text_sz,
          (unsigned long long)entry);
}

static const rdesc and_arm_rt[NREL] = {
    {0, 0},   {0, 0},   {32, 2},  {24, 29}, {24, 28}, {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc and_a64_rt[NREL] = {
    {0, 0},   {0, 0},   {32, 258}, {26, 282}, {26, 283}, {19, 264},
    {21, 274},{0, 0},   {0, 0},    {0, 0},    {0, 0}};
static const rdesc and_x86_rt[NREL] = {
    {0, 0},   {32, 2},  {32, 1},  {0, 0},   {0, 0},   {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc and_x64_rt[NREL] = {
    {0, 0},   {32, 2},  {0, 0},   {0, 0},   {0, 0},   {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};

static format_machine_info_t *and_infos = NULL;

static void android_register(void) __attribute__((constructor));
static void android_register(void) {
  format_machine_info_t *infos = NULL;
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
  FMT_MACHINE(a1, "arm", 40, and_arm_rt);
  FMT_MACHINE(a2, "arm64", 183, and_a64_rt);
  FMT_MACHINE(a3, "x86", 3, and_x86_rt);
  FMT_MACHINE(a4, "x86_64", 62, and_x64_rt);
#undef FMT_MACHINE
  static format_module_t m;
  m.name = "android";
  m.format_machine_info_arr = infos;
  register_format_module(&m, android_link);
}

#endif
