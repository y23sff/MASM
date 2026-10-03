#ifndef MASM_COFF_H
#define MASM_COFF_H

#include "../core.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COFF_MACHINE_I386   0x014C
#define COFF_MACHINE_AMD64  0x8664
#define COFF_MACHINE_ARM    0x01C0
#define COFF_MACHINE_ARM64  0xAA64

#define IMAGE_REL_I386_DIR32    0x0006
#define IMAGE_REL_I386_REL32    0x0014
#define IMAGE_REL_AMD64_REL32   0x0004
#define IMAGE_REL_ARM_ADDR32    0x0001
#define IMAGE_REL_ARM_BRANCH24  0x0003
#define IMAGE_REL_ARM64_ADDR32  0x0001
#define IMAGE_REL_ARM64_BRANCH26 0x0003
#define IMAGE_REL_ARM64_REL21   0x0005
#define IMAGE_REL_ARM64_BRANCH19 0x000F

#define COFF_SYM_NULL      0
#define COFF_SYM_EXTERNAL  2
#define COFF_SYM_STATIC    3
#define COFF_TYPE_FUNCTION 0x20

#define COFF_SEC_CNT_CODE 0x00000020
#define COFF_SEC_INIT_DATA 0x00000040
#define COFF_SEC_UNINIT_DATA 0x00000080
#define COFF_SEC_MEM_READ 0x40000000
#define COFF_SEC_MEM_WRITE 0x80000000
#define COFF_SEC_MEM_EXECUTE 0x20000000

static const rdesc coff_x64_rt[NREL] = {
    {0, 0},   {32, 4},  {0, 0},   {0, 0},   {0, 0},   {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc coff_x86_rt[NREL] = {
    {0, 0},   {32, 0x14},{32, 6}, {0, 0},   {0, 0},   {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc coff_arm_rt[NREL] = {
    {0, 0},   {0, 0},   {32, 1},  {24, 3},  {24, 3},  {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc coff_a64_rt[NREL] = {
    {0, 0},   {0, 0},   {32, 1},   {26, 3},   {26, 3},   {19, 0x0F},
    {21, 5},  {0, 0},   {0, 0},    {0, 0},    {0, 0}};



static uint32_t coff_secsym(SECTION s) {
  switch (s) {
  case SECTION_TEXT:
    return 1;
  case SECTION_RODATA:
    return 3;
  case SECTION_DATA:
    return 5;
  case SECTION_BSS:
    return 7;
  default:
    return 0;
  }
}

static uint32_t coff_sym_index(Context *ctx, rel *r) {
  if (r->section != SECTION_NULL || !r->name)
    return coff_secsym(r->section);
  for (size_t i = 0; i < arr_len(B.syms); i++)
    if (B.syms[i].kind == SYM_EXTERN &&
        strcmp(B.syms[i].name, r->name) == 0)
      return (arr_len(B.syms) == 0 ? 10u : 9u) + (uint32_t)i;
  fprintf(stderr, "masm: coff: extern symbol '%s' not declared\n", r->name);
  exit(1);
}

static void coff_w8(FILE *o, uint32_t v) { fputc((int)(v & 0xFF), o); }
static void coff_w16(FILE *o, uint32_t v) {
  coff_w8(o, v);
  coff_w8(o, v >> 8);
}
static void coff_w32(FILE *o, uint32_t v) {
  coff_w16(o, v);
  coff_w16(o, v >> 16);
}

static void coff_link(Context *ctx, char *output_file) {
  arch_module_t *ai = B.arch;
  format_module_t *fmod = safe_find_format(ctx->format_module_name);
  format_machine_info_t *fm = fmt_machine_info(fmod, ai->name);
  if (!fm) {
    fprintf(stderr, "masm: coff: arch not in registry\n");
    exit(1);
  }
  int machine = (int)fm->machine_info;
  long text_sz = (long)arr_len(ctx->text_arr);
  uint8_t *coff_text_p = ctx->text_arr;
  long ro_sz = (long)arr_len(ctx->rodata_arr);
  uint8_t *coff_ro_p = ctx->rodata_arr;
  long da_sz = (long)arr_len(ctx->data_arr);
  uint8_t *coff_da_p = ctx->data_arr;
  uint64_t bss_sz = ctx->bss_size;
  int nsyms = (int)arr_len(B.syms);
  int nrelocs = (int)arr_len(B.relocs);
  if (bss_sz > 0xFFFFFFFFull) {
    fprintf(stderr, "masm: coff: bss too large\n");
    exit(1);
  }
  int nrel = 0;
  for (int i = 0; i < nrelocs; i++) {
    rel *r = &B.relocs[i];
    if (!fm->relocation_size_arr[r->type]) {
      fprintf(stderr, "masm: coff: reloc kind %u not supported on %s\n",
              (unsigned)r->type, ai->name);
      exit(1);
    }
    rel_embed_fm(ai->name, fm, ctx->text_arr, r);
    nrel++;
  }
  uint32_t headers = 20 + 4 * 40;
  uint64_t text_off = headers;
  uint64_t ro_off = text_off + (uint64_t)text_sz;
  uint64_t da_off = ro_off + (uint64_t)ro_sz;
  uint64_t rel_off = da_off + (uint64_t)da_sz;
  rel_off = (rel_off + 1) & ~(uint64_t)1;
  uint64_t rel_bytes = (uint64_t)nrel * 10;
  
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
static uint8_t coff_strt[8192];
  uint32_t strt_used = 4;
  uint32_t *coff_stroff =
      (uint32_t *)malloc(sizeof(uint32_t) * (size_t)(nsyms + 1));
  if (!coff_stroff) {
    fprintf(stderr, "masm: coff: out of memory\n");
    exit(1);
  }
  for (int i = 0; i < nsyms && i < 256; i++) {
    size_t l = strlen(B.syms[i].name);
    coff_stroff[i] = 0;
    if (l > 8) {
      if (strt_used + l + 1 > sizeof coff_strt) {
        fprintf(stderr, "masm: coff: string table full\n");
        exit(1);
      }
      coff_stroff[i] = strt_used;
      memcpy(coff_strt + strt_used, B.syms[i].name, l + 1);
      strt_used += (uint32_t)(l + 1);
    }
  }

  uint64_t sym_off = rel_off + rel_bytes;
  sym_off = (sym_off + 3) & ~(uint64_t)3;
  FILE *o = fopen(output_file, "wb");
  if (!o) {
    fprintf(stderr, "masm: cannot write %s\n", output_file);
    exit(1);
  }
  coff_w16(o, (uint32_t)machine);
  coff_w16(o, 4);
  coff_w32(o, 0);
  coff_w32(o, (uint32_t)sym_off);
  coff_w32(o, (uint32_t)((nsyms ? 9 : 10) + nsyms));
  coff_w16(o, 0);
  coff_w16(o, 0);
  static const char *names[4] = {".text", ".rdata", ".data", ".bss"};
  for (int i = 0; i < 4; i++) {
    char nm[8] = {0};
    memcpy(nm, names[i], strlen(names[i]));
    fwrite(nm, 1, 8, o);
  uint32_t flags = i == 0
                       ? COFF_SEC_CNT_CODE | COFF_SEC_MEM_EXECUTE |
                             COFF_SEC_MEM_READ
                   : i == 1 ? COFF_SEC_CNT_CODE | COFF_SEC_MEM_READ
                   : i == 2 ? COFF_SEC_INIT_DATA | COFF_SEC_MEM_READ |
                             COFF_SEC_MEM_WRITE
                            : COFF_SEC_UNINIT_DATA | COFF_SEC_MEM_READ |
                                  COFF_SEC_MEM_WRITE;
    long sz = i == 0 ? text_sz : i == 1 ? ro_sz : da_sz;
    uint64_t vsz = i == 3 ? bss_sz : (uint64_t)sz;
    uint64_t raw = i == 3 ? 0 : (uint64_t)sz;
    uint64_t off = i == 0 ? text_off : i == 1 ? ro_off : da_off;
    if (i == 3)
      off = da_off + (uint64_t)da_sz;
    coff_w32(o, (uint32_t)vsz);
    coff_w32(o, 0);
    coff_w32(o, (uint32_t)raw);
    coff_w32(o, (uint32_t)(raw ? off : 0));
    coff_w32(o, (uint32_t)(i == 0 && nrel ? rel_off : 0));
    coff_w32(o, 0);
    coff_w16(o, (uint32_t)(i == 0 ? nrel : 0));
    coff_w16(o, 0);
    coff_w32(o, flags);
  }
  fwrite(coff_text_p, 1, (size_t)text_sz, o);
  fwrite(coff_ro_p, 1, (size_t)ro_sz, o);
  fwrite(coff_da_p, 1, (size_t)da_sz, o);
  while ((uint64_t)ftell(o) < rel_off)
    fputc(0, o);
  for (int i = 0; i < nrelocs; i++) {
    rel *r = &B.relocs[i];
    coff_w32(o, (uint32_t)r->adrs);
    coff_w32(o, coff_sym_index(ctx, r));
    coff_w16(o, (uint32_t)fm->relocation_info_arr[r->type]);
  }
  while ((uint64_t)ftell(o) < sym_off)
    fputc(0, o);
  static const uint8_t sym_pad[18] = {0};
  fwrite(sym_pad, 1, 18, o);
  for (int i = 0; i < 4; i++) {
    char nm[8] = {0};
    memcpy(nm, names[i], strlen(names[i]));
    fwrite(nm, 1, 8, o);
    coff_w32(o, 0);
    coff_w16(o, 0);
    coff_w16(o, 0);
    fputc(COFF_SYM_STATIC, o);
    fputc(0, o);
    coff_w16(o, (uint32_t)(i + 1));
    long sz = i == 0 ? text_sz : i == 1 ? ro_sz : da_sz;
    uint64_t vsz = i == 3 ? bss_sz : (uint64_t)sz;
    coff_w32(o, (uint32_t)vsz);
    coff_w16(o, (uint32_t)(i == 0 ? nrel : 0));
    coff_w16(o, 0);
    coff_w32(o, 0);
    coff_w16(o, (uint32_t)(i + 1));
    coff_w16(o, 0);
    coff_w16(o, 0);
  }
  if (nsyms == 0) {
    fwrite("_start", 1, 7, o);
    coff_w32(o, B.has_start ? (uint32_t)B.start_off : 0);
    coff_w16(o, COFF_TYPE_FUNCTION);
    fputc(COFF_SYM_EXTERNAL, o);
    fputc(0, o);
    coff_w16(o, 1);
  }
  for (int i = 0; i < nsyms; i++) {
    sym *us = &B.syms[i];
    char nm[8] = {0};
    size_t l = strlen(us->name);
    if (l <= 8)
      memcpy(nm, us->name, l);
    else
      snprintf(nm, sizeof nm, "/%u", coff_stroff[i]);
    fwrite(nm, 1, 8, o);
    coff_w32(o, us->kind == SYM_EXPORT ? (uint32_t)us->off : 0);
    coff_w16(o, 0);
    coff_w16(o, us->kind == SYM_EXPORT ? COFF_TYPE_FUNCTION : 0);
    fputc(COFF_SYM_EXTERNAL, o);
    fputc(0, o);
    uint16_t secnum = 0;
    if (us->kind == SYM_EXPORT)
      secnum = us->section == SECTION_TEXT     ? 1
               : us->section == SECTION_RODATA ? 2
               : us->section == SECTION_DATA   ? 3
                                               : 4;
    coff_w16(o, secnum);
  }
  coff_w32(o, strt_used);
  if (strt_used > 4)
    fwrite(coff_strt + 4, 1, strt_used - 4, o);
  free(coff_stroff);
  fclose(o);
  fprintf(stderr, "[+] coff: wrote %s (%ld text, %ld rdata, %d relocs)\n",
          output_file, text_sz, ro_sz, nrel);
}


static void coff_register(void) __attribute__((constructor));
static void coff_register(void) {
  format_machine_info_t *infos = NULL;
  FMT_MACHINE(c1, "x86_64", 0x8664, coff_x64_rt);
  FMT_MACHINE(c2, "x86", 0x14C, coff_x86_rt);
  FMT_MACHINE(c3, "arm", 0x1C0, coff_arm_rt);
  FMT_MACHINE(c4, "arm64", 0xAA64, coff_a64_rt);
  static format_module_t m;
  m.name = "coff";
  m.format_machine_info_arr = infos;
  register_format_module(&m, coff_link);
}

#endif
