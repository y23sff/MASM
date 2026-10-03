#ifndef MASM_WASM_FORMAT_H
#define MASM_WASM_FORMAT_H

#include "../core.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void wasm_finish(Context *ctx);

static uint8_t wf_body[1 << 18];

static void wf_u8(FILE *o, uint32_t v) { fputc((int)(v & 0xFF), o); }
static void wf_uleb(FILE *o, uint32_t v) {
  do {
    uint8_t b = (uint8_t)(v & 0x7F);
    v >>= 7;
    if (v)
      b |= 0x80;
    wf_u8(o, b);
  } while (v);
}

static void wf_section(FILE *o, uint8_t id, const uint8_t *p, uint32_t n) {
  wf_u8(o, id);
  wf_uleb(o, n);
  if (n && fwrite(p, 1, n, o) != n) {
    fprintf(stderr, "masm: wasm: write failed\n");
    exit(1);
  }
}

static void wasmobj_link(Context *ctx, char *output_file) {
  arch_module_t *ai = B.arch;
  format_module_t *fmod = safe_find_format(ctx->format_module_name);
  if (!fmt_machine_info(fmod, ai->name)) {
    fprintf(stderr, "masm: wasm: arch not in registry\n");
    exit(1);
  }
  if (arr_len(ctx->rodata_arr) || arr_len(ctx->data_arr))
    fprintf(stderr, "masm: wasm: warning: data sections ignored in v1\n");
  wasm_finish(ctx);
  long n = (long)arr_len(ctx->text_arr);
  if (n > (long)sizeof wf_body) {
    fprintf(stderr, "masm: wasm: code too large\n");
    exit(1);
  }
  if (n)
    memcpy(wf_body, ctx->text_arr, (size_t)n);
  FILE *o = fopen(output_file, "wb");
  if (!o) {
    fprintf(stderr, "masm: cannot write %s\n", output_file);
    exit(1);
  }
  wf_u8(o, 0x00);
  wf_u8(o, 0x61);
  wf_u8(o, 0x73);
  wf_u8(o, 0x6D);
  wf_u8(o, 0x01);
  wf_u8(o, 0x00);
  wf_u8(o, 0x00);
  wf_u8(o, 0x00);
  uint8_t type_sec[] = {0x01, 0x60, 0x00, 0x00};
  wf_section(o, 1, type_sec, sizeof type_sec);
  uint8_t func_sec[] = {0x01, 0x00};
  wf_section(o, 3, func_sec, sizeof func_sec);
  uint8_t export_sec[] = {0x01, 0x04, 'm', 'a', 'i', 'n', 0x00, 0x00};
  wf_section(o, 7, export_sec, sizeof export_sec);
  wf_u8(o, 10);
  wf_uleb(o, (uint32_t)(n + 1));
  wf_uleb(o, 0x01);
  if (n && fwrite(wf_body, 1, (size_t)n, o) != (size_t)n) {
    fprintf(stderr, "masm: wasm: write failed\n");
    exit(1);
  }
  fclose(o);
  fprintf(stderr, "[+] wasm: wrote %s (%ld code bytes)\n", output_file, n);
}

static format_machine_info_t *wasm_infos = NULL;

static void wasmobj_register(void) __attribute__((constructor));
static void wasmobj_register(void) {
  static uint16_t dummy_sz[NREL];
  static uint64_t dummy_inf[NREL];
  format_machine_info_t w32;
  w32.name = "wasm32";
  w32.machine_info = 0;
  w32.relocation_size_arr = dummy_sz;
  w32.relocation_info_arr = dummy_inf;
  arr_push(wasm_infos, w32);
  format_machine_info_t w64;
  w64.name = "wasm64";
  w64.machine_info = 0;
  w64.relocation_size_arr = dummy_sz;
  w64.relocation_info_arr = dummy_inf;
  arr_push(wasm_infos, w64);
  static format_module_t m;
  m.name = "wasm";
  m.format_machine_info_arr = wasm_infos;
  register_format_module(&m, wasmobj_link);
}

#endif
