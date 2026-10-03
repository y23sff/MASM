#ifndef MASM_BIN_H
#define MASM_BIN_H

#include "../core.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const rdesc bin_x64_rt[NREL] = {
    {0, 0},   {32, 2},  {0, 0},   {0, 0},   {0, 0},   {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc bin_x86_rt[NREL] = {
    {0, 0},   {32, 2},  {32, 1},  {0, 0},   {0, 0},   {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc bin_arm_rt[NREL] = {
    {0, 0},   {0, 0},   {32, 2},  {24, 29}, {24, 28}, {0, 0},
    {0, 0},   {0, 0},   {0, 0},   {0, 0},   {0, 0}};
static const rdesc bin_a64_rt[NREL] = {
    {0, 0},   {0, 0},   {32, 258}, {26, 282}, {26, 283}, {19, 264},
    {21, 274},{0, 0},   {0, 0},    {0, 0},    {0, 0}};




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

static void bin_link(Context *ctx, char *output_file) {
  arch_module_t *ai = B.arch;
  format_module_t *fmod = safe_find_format(ctx->format_module_name);
  format_machine_info_t *fm = fmt_machine_info(fmod, ai->name);
  if (!fm) {
    fprintf(stderr, "masm: bin: arch not in registry\n");
    exit(1);
  }
  long text_sz = (long)arr_len(ctx->text_arr);
  uint8_t *bin_text_p = ctx->text_arr;
  long ro_sz = (long)arr_len(ctx->rodata_arr);
  uint8_t *bin_ro_p = ctx->rodata_arr;
  long da_sz = (long)arr_len(ctx->data_arr);
  uint8_t *bin_da_p = ctx->data_arr;
  uint64_t bss_sz = ctx->bss_size;
  (void)bss_sz;
  int nsyms = (int)arr_len(B.syms);
  (void)nsyms;
  int nrelocs = (int)arr_len(B.relocs);

  if (nrelocs) {
    fprintf(stderr,
            "masm: bin: %d relocations resolved statically "
            "(addresses are section relative)\n",
            nrelocs);
    for (int i = 0; i < nrelocs; i++) {
      rel *r = &B.relocs[i];
      if (r->section == SECTION_NULL && r->name) {
        fprintf(stderr,
                "masm: bin: extern '%s' can not be resolved in a flat "
                "binary\n",
                r->name);
        exit(1);
      }
      rel_embed_fm(ai->name, fm, ctx->text_arr, r);
    }
  }

  FILE *o = fopen(output_file, "wb");
  if (!o) {
    fprintf(stderr, "masm: cannot write %s\n", output_file);
    exit(1);
  }
  if (fwrite(bin_text_p, 1, (size_t)text_sz, o) != (size_t)text_sz ||
      (ro_sz && fwrite(bin_ro_p, 1, (size_t)ro_sz, o) != (size_t)ro_sz) ||
      (da_sz && fwrite(bin_da_p, 1, (size_t)da_sz, o) != (size_t)da_sz)) {
    fprintf(stderr, "masm: bin: write failed\n");
    exit(1);
  }
  if (B.real_used && strcmp(B.arch->name, "x86") == 0 &&
      text_sz + ro_sz + da_sz <= 508) {
    long cur = ftell(o);
    while (cur < 510) {
      fputc(0, o);
      cur++;
    }
    fputc(0x55, o);
    fputc(0xAA, o);
  }
  fclose(o);
  fprintf(stderr, "[+] bin: wrote %s (%ld text, %ld rodata, %ld data)\n",
          output_file, text_sz, ro_sz, da_sz);
}


static void bin_register(void) __attribute__((constructor));
static void bin_register(void) {
  format_machine_info_t *infos = NULL;
  FMT_MACHINE(b1, "x86_64", 0, bin_x64_rt);
  FMT_MACHINE(b2, "x86", 0, bin_x86_rt);
  FMT_MACHINE(b3, "arm", 0, bin_arm_rt);
  FMT_MACHINE(b4, "arm64", 0, bin_a64_rt);

  static format_module_t m;
  m.name = "bin";
  m.format_machine_info_arr = infos;
  register_format_module(&m, bin_link);
}

#endif
