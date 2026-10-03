
#include "core.h"
#include <stdarg.h>

#define NREL 11

typedef struct {
  unsigned char bits;
  unsigned short info;
} rdesc;

typedef enum {
  WIDTH_NULL = 0,
  WIDTH_BYTE,
  WIDTH_WORD,
  WIDTH_DWORD,
  WIDTH_QWORD
} WIDTH;

typedef enum {
  REL_NONE = 0,
  REL_PC32,
  REL_ABS32,
  REL_BRJMP,
  REL_BRCALL,
  REL_BCC19,
  REL_ADR21,
  RV_HI20,
  RV_LO12,
  RV_JAL,
  RV_BRANCH
} RELK;

typedef struct {
  uint64_t adrs;
  SECTION section;
  int64_t addend;
  uint8_t type;
  const char *name;
} rel;

typedef enum { SYM_NULL, SYM_EXPORT, SYM_EXTERN } SYMK;

typedef struct {
  char name[64];
  uint8_t kind;
  SECTION section;
  uint64_t off;
} sym;

typedef void (*parse)(Context *ctx, char *input_file);
typedef void (*encode_rich)(Context *ctx, char *mnemonic, WIDTH width,
                            OPERAND oa, uint64_t ia, rel ra, OPERAND ob,
                            uint64_t ib, rel rb);

typedef struct {
  rel *relocs;
  sym *syms;
  uint64_t text_len;
  int dry;
  int optimize;
  int has_start;
  int real_used;
  uint64_t start_off;
  WIDTH width;
  rel rel_a, rel_b;
  arch_module_t *arch;
} build;

extern build B;
extern uint32_t masm_line;
void masm_dief(const char *who, const char *fmt, ...);

void ctx_text(Context *c, const void *p, size_t n);
void ctx_rodata(Context *c, const void *p, size_t n);
void ctx_data(Context *c, const void *p, size_t n);

typedef struct {
  WIDTH width;
  uint64_t ia, ib, ic;
  rel ra, rb;
  int nops;
} masm_ops;
uint64_t ctx_text_len(Context *c);

rel *ctx_new_rel(Context *c);
sym *ctx_new_sym(Context *c);
int ctx_nrelocs(Context *c);
int ctx_nsyms(Context *c);

void register_parser(const char *name, parse p);
parse find_parser(const char *name);
void register_arch_module(arch_module_t *m);
arch_module_t *safe_find_arch(const char *name);
void register_swc(const char *arch, const uint8_t *blob, int len);
int masm_blob(const char *arch, int which, const uint8_t **blob, int *len);
void register_format_module(format_module_t *m, link fn);
format_module_t *safe_find_format(const char *name);
link find_format_link(const char *name);
format_machine_info_t *fmt_machine_info(format_module_t *f, const char *arch);
void rel_embed_fm(const char *archname, format_machine_info_t *fm,
                  uint8_t *buf, rel *r);

#include "arch/arm.h"
#include "arch/arm64.h"
#include "arch/riscv.h"
#include "arch/wasm.h"
#include "arch/x86.h"
#include "format/android.h"
#include "format/bin.h"
#include "format/coff.h"
#include "format/elf.h"
#include "format/macho.h"
#include "format/wasm.h"
#include "syntax.h"

static const char *default_format(const char *arch) {
  if (strcmp(arch, "wasm32") == 0 || strcmp(arch, "wasm64") == 0)
    return "wasm";
  if (strcmp(arch, "arm") == 0 || strcmp(arch, "arm64") == 0)
    return "android";
  if (strcmp(arch, "x86_16") == 0)
    return "bin";
  if (strcmp(arch, "x86") == 0 || strcmp(arch, "arm") == 0 ||
      strcmp(arch, "rv32gc") == 0)
    return "elf32";
  return "elf64";
}

int main(int argc, char **argv) {
  const char *in = NULL;
  const char *out = "a.o";
  const char *arch = "x86_64";
  const char *fmt = NULL;

  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-o") == 0 && i + 1 < argc)
      out = argv[++i];
    else if (strcmp(argv[i], "-a") == 0 && i + 1 < argc)
      arch = argv[++i];
    else if (strcmp(argv[i], "-f") == 0 && i + 1 < argc)
      fmt = argv[++i];
    else if (strcmp(argv[i], "-O") == 0)
      B.optimize = 1;
    else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc)
      i++;
    else if (argv[i][0] != '-')
      in = argv[i];
    else {
      fputs("usage: masm [-a arch] [-f format] [-O] [-o out] input.s\n"
            "  arch:   x86_64 x86 x86_16 arm arm64 rv32gc rv64gc wasm32 wasm64\n"
            "  format: elf64 elf32 coff macho bin android wasm\n"
            "  syntax: x26a (default, # directives, [REAL] kernel mode)\n",
            stderr);
      return 2;
    }
  }
  if (!in) {
    fputs("usage: masm [-a arch] [-f format] [-O] [-o out] input.s\n", stderr);
    return 2;
  }
  if (!fmt)
    fmt = default_format(arch);

  B.arch = safe_find_arch(arch);
  if (!B.arch || !B.arch->encoder) {
    fprintf(stderr, "masm: arch '%s' not registered\n", arch);
    return 1;
  }
  if (!safe_find_format(fmt) || !find_format_link(fmt)) {
    fprintf(stderr, "masm: format '%s' not registered\n", fmt);
    return 1;
  }
  parse pfn = find_parser("x26a");
  if (!pfn) {
    fprintf(stderr, "masm: syntax not registered\n");
    return 1;
  }

  fprintf(stderr, "[+] arch %s\n", B.arch->name);
  fprintf(stderr, "[+] format %s\n", fmt);

  Context ctx;
  memset(&ctx, 0, sizeof ctx);
  ctx.inputFile = (char *)in;
  ctx.arch_module_name = (char *)arch;
  ctx.format_module_name = (char *)fmt;
  B.dry = 1;

  pfn(&ctx, (char *)in);
  find_format_link(fmt)(&ctx, (char *)out);

  arr_free(ctx.text_arr);
  arr_free(ctx.rodata_arr);
  arr_free(ctx.data_arr);
  arr_free(B.relocs);
  arr_free(B.syms);
  return 0;
}


build B;
uint32_t masm_line = 0;

typedef struct {
  char name[32];
  parse fn;
} parser_entry;

typedef struct {
  char name[32];
  link fn;
  format_module_t *meta;
} format_entry;

typedef struct {
  char name[32];
  const uint8_t *blob;
  int len;
} swc_entry;

static parser_entry *parser_arr = NULL;
static format_entry *format_arr = NULL;
static swc_entry *swc_arr = NULL;

void masm_dief(const char *who, const char *fmt, ...) {
  va_list ap;
  if (masm_line)
    fprintf(stderr, "masm: line %u: %s: ", masm_line, who);
  else
    fprintf(stderr, "masm: %s: ", who);
  va_start(ap, fmt);
  vfprintf(stderr, fmt, ap);
  va_end(ap);
  fputc('\n', stderr);
  exit(1);
}

void ctx_text(Context *c, const void *p, size_t n) {
  const uint8_t *b = (const uint8_t *)p;
  B.text_len += (uint64_t)n;
  if (B.dry)
    return;
  for (size_t i = 0; i < n; i++)
    arr_push(c->text_arr, b[i]);
}

void ctx_rodata(Context *c, const void *p, size_t n) {
  const uint8_t *b = (const uint8_t *)p;
  for (size_t i = 0; i < n; i++)
    arr_push(c->rodata_arr, b[i]);
}

void ctx_data(Context *c, const void *p, size_t n) {
  const uint8_t *b = (const uint8_t *)p;
  for (size_t i = 0; i < n; i++)
    arr_push(c->data_arr, b[i]);
}

uint64_t ctx_text_len(Context *c) {
  (void)c;
  return B.text_len;
}

rel *ctx_new_rel(Context *c) {
  (void)c;
  rel r;
  memset(&r, 0, sizeof r);
  arr_push(B.relocs, r);
  return &B.relocs[arr_len(B.relocs) - 1];
}

sym *ctx_new_sym(Context *c) {
  (void)c;
  sym s;
  memset(&s, 0, sizeof s);
  arr_push(B.syms, s);
  return &B.syms[arr_len(B.syms) - 1];
}

int ctx_nrelocs(Context *c) {
  (void)c;
  return (int)arr_len(B.relocs);
}

int ctx_nsyms(Context *c) {
  (void)c;
  return (int)arr_len(B.syms);
}

void register_parser(const char *name, parse p) {
  parser_entry e;
  snprintf(e.name, sizeof e.name, "%s", name);
  e.fn = p;
  arr_push(parser_arr, e);
}

parse find_parser(const char *name) {
  for (size_t i = 0; i < arr_len(parser_arr); i++)
    if (strcmp(parser_arr[i].name, name) == 0)
      return parser_arr[i].fn;
  return NULL;
}

void register_arch_module(arch_module_t *m) {
  arr_push(arch_registry_arr, *m);
}

arch_module_t *safe_find_arch(const char *name) {
  for (size_t i = 0; i < arr_len(arch_registry_arr); i++)
    if (strcmp(arch_registry_arr[i].name, name) == 0)
      return &arch_registry_arr[i];
  return NULL;
}

void register_swc(const char *arch, const uint8_t *blob, int len) {
  swc_entry e;
  snprintf(e.name, sizeof e.name, "%s", arch);
  e.blob = blob;
  e.len = len;
  arr_push(swc_arr, e);
}

int masm_blob(const char *arch, int which, const uint8_t **blob, int *len) {
  if (which == 2) {
    for (size_t i = 0; i < arr_len(swc_arr); i++)
      if (strcmp(swc_arr[i].name, arch) == 0) {
        *blob = swc_arr[i].blob;
        *len = swc_arr[i].len;
        return 1;
      }
    return 0;
  }
  arch_module_t *m = safe_find_arch(arch);
  if (!m)
    return 0;
  if (which == 1) {
    if (!m->interrupt_entry_arr)
      return 0;
    *blob = m->interrupt_entry_arr;
    *len = (int)arr_len(m->interrupt_entry_arr);
  } else {
    if (!m->syscall_entry_arr)
      return 0;
    *blob = m->syscall_entry_arr;
    *len = (int)arr_len(m->syscall_entry_arr);
  }
  return 1;
}

void register_format_module(format_module_t *m, link fn) {
  format_entry e;
  snprintf(e.name, sizeof e.name, "%s", m->name);
  e.fn = fn;
  e.meta = m;
  arr_push(format_arr, e);
  arr_push(format_registry_arr, *m);
}

format_module_t *safe_find_format(const char *name) {
  for (size_t i = 0; i < arr_len(format_arr); i++)
    if (strcmp(format_arr[i].name, name) == 0)
      return format_arr[i].meta;
  return NULL;
}

link find_format_link(const char *name) {
  for (size_t i = 0; i < arr_len(format_arr); i++)
    if (strcmp(format_arr[i].name, name) == 0)
      return format_arr[i].fn;
  return NULL;
}

format_machine_info_t *fmt_machine_info(format_module_t *f, const char *arch) {
  size_t n = arr_len(f->format_machine_info_arr);
  for (size_t i = 0; i < n; i++)
    if (strcmp(f->format_machine_info_arr[i].name, arch) == 0)
      return &f->format_machine_info_arr[i];
  return NULL;
}

static uint32_t fm_r32(const uint8_t *b, uint64_t at) {
  return (uint32_t)b[at] | ((uint32_t)b[at + 1] << 8) |
         ((uint32_t)b[at + 2] << 16) | ((uint32_t)b[at + 3] << 24);
}

static void fm_w32(uint8_t *b, uint64_t at, uint32_t v) {
  b[at] = (uint8_t)v;
  b[at + 1] = (uint8_t)(v >> 8);
  b[at + 2] = (uint8_t)(v >> 16);
  b[at + 3] = (uint8_t)(v >> 24);
}

void rel_embed_fm(const char *archname, format_machine_info_t *fm,
                  uint8_t *buf, rel *r) {
  int bits = fm && fm->relocation_size_arr ? fm->relocation_size_arr[r->type]
                                           : 0;
  if (!bits) {
    fprintf(stderr, "masm: %s: relocation kind %d not supported here\n",
            archname, (int)r->type);
    exit(1);
  }
  int64_t a = r->addend;
  uint32_t w = fm_r32(buf, r->adrs);
  if (bits == 32) {
    fm_w32(buf, r->adrs, (uint32_t)(int32_t)a);
    return;
  }
  if (bits == 24) {
    w = (w & 0xFF000000u) | ((uint32_t)(a >> 2) & 0x00FFFFFFu);
    fm_w32(buf, r->adrs, w);
    return;
  }
  if (bits == 26) {
    w = (w & 0xFC000000u) | ((uint32_t)(a >> 2) & 0x03FFFFFFu);
    fm_w32(buf, r->adrs, w);
    return;
  }
  if (bits == 21) {
    uint32_t imm = (uint32_t)a & 0x1FFFFFu;
    w = (w & 0x9F00001Fu) | ((imm & 3u) << 29) | (((imm >> 2) & 0x7FFFFu) << 5);
    fm_w32(buf, r->adrs, w);
    return;
  }
  if (bits == 19) {
    w = (w & 0xFFFF00E0u) | (((uint32_t)(a >> 2) & 0x7FFFFu) << 5);
    fm_w32(buf, r->adrs, w);
    return;
  }
  fprintf(stderr, "masm: %s: can not embed %d bit relocation\n", archname,
          bits);
  exit(1);
}

