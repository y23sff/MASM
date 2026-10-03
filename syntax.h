#ifndef MASM_SYNTAX_H
#define MASM_SYNTAX_H

#include "core.h"
#include <ctype.h>
#include <errno.h>

#define SX_MAX_SRC (1u << 22)
#define SX_MAX_LINE 512
#define SX_MAX_NAME 64
#define SX_MAX_PATH 512
#define SX_MAX_DEFS 256
#define SX_MAX_INC 64
#define SX_MAX_IF 32
#define SX_MAX_PEND 128
#define SX_NOP_MIN 16

typedef struct {
  char name[SX_MAX_NAME];
  SECTION section;
  uint64_t off;
  int defined;
} sx_label;

typedef struct {
  char mn[SX_MAX_NAME + 8];
  WIDTH width;
  OPERAND oa, ob;
  uint64_t ia, ib;
  rel ra, rb;
  char name_a[SX_MAX_NAME];
  char name_b[SX_MAX_NAME];
  uint64_t ic;
  int nops;
  int priv;
  uint32_t line;
} sx_instr;

static char sx_src[SX_MAX_SRC];
static size_t sx_len;
static char sx_defs[SX_MAX_DEFS][SX_MAX_NAME];
static int sx_ndefs;
static char sx_inc[SX_MAX_INC][SX_MAX_PATH];
static int sx_ninc;
static int sx_ifs[SX_MAX_IF];
static int sx_nif;
static char sx_pend[SX_MAX_PEND][SX_MAX_NAME];
static int sx_npend;
static char sx_cur[SX_MAX_PATH];
static int sx_real;
static SECTION sx_sec;
static uint32_t sx_lineno;
static Context *sx_ctx;
static sx_label *sx_labs = NULL;
static sx_instr *sx_ins = NULL;

static const char *const sx_jcc[] = {
    "je",  "jz",  "jne", "jnz", "jb",  "jc",  "jnae", "jae", "jnb",
    "jnc", "jbe", "jna", "ja",  "jnbe", "js", "jns",  "jl",  "jnge",
    "jge", "jnl", "jle", "jng", "jg",  "jnle", "jo", "jno"};

static void sx_die(const char *msg) {
  fprintf(stderr, "masm: line %u: %s\n", sx_lineno, msg);
  exit(1);
}

static void sx_die2(const char *msg, const char *what) {
  fprintf(stderr, "masm: line %u: %s '%s'\n", sx_lineno, msg, what);
  exit(1);
}

static void sx_add(const char *s, size_t n) {
  if (sx_len + n + 1 >= SX_MAX_SRC)
    sx_die("source too large");
  memcpy(sx_src + sx_len, s, n);
  sx_len += n;
}

static char *sx_trim(char *s) {
  while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
    s++;
  size_t n = strlen(s);
  while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' ||
               s[n - 1] == '\n'))
    s[--n] = 0;
  return s;
}

static int sx_has_def(const char *n) {
  for (int i = 0; i < sx_ndefs; i++)
    if (strcmp(sx_defs[i], n) == 0)
      return 1;
  return 0;
}

static int sx_taking(void) {
  for (int i = 0; i < sx_nif; i++)
    if (!sx_ifs[i])
      return 0;
  return 1;
}

static int sx_seen(const char *p) {
  for (int i = 0; i < sx_ninc; i++)
    if (strcmp(sx_inc[i], p) == 0)
      return 1;
  return 0;
}

static int sx_valid_lab(const char *s) {
  if (!s || !*s)
    return 0;
  if (!(isalpha((unsigned char)*s) || *s == '_' || *s == '.' || *s == '$'))
    return 0;
  for (const char *p = s + 1; *p; p++)
    if (!(isalnum((unsigned char)*p) || *p == '_' || *p == '.' || *p == '$'))
      return 0;
  return 1;
}

static void sx_builtin(const char *prefix, const char *name) {
  char b[SX_MAX_NAME];
  size_t n = 0;
  while (name[n] && n + 8 < sizeof b) {
    b[n] = (char)toupper((unsigned char)name[n]);
    n++;
  }
  b[n] = 0;
  char full[SX_MAX_NAME + 16];
  snprintf(full, sizeof full, "%s_%s", prefix, b);
  if (sx_has_def(full))
    return;
  if (sx_ndefs >= SX_MAX_DEFS)
    sx_die("too many defines");
  snprintf(sx_defs[sx_ndefs++], SX_MAX_NAME, "%s", full);
}

static void sx_resolve_path(const char *in, char *out, size_t cap) {
  char buf[SX_MAX_PATH];
  if (in[0] == '/') {
    snprintf(buf, sizeof buf, "%s", in);
  } else {
    const char *slash = strrchr(sx_cur, '/');
    if (slash)
      snprintf(buf, sizeof buf, "%.*s/%s", (int)(slash - sx_cur), sx_cur, in);
    else
      snprintf(buf, sizeof buf, "%s", in);
  }
  char rp[SX_MAX_PATH];
  if (realpath(buf, rp))
    snprintf(out, cap, "%s", rp);
  else
    snprintf(out, cap, "%s", buf);
}

static uint64_t sx_secoff(void) {
  switch (sx_sec) {
  case SECTION_TEXT:
    return B.text_len;
  case SECTION_RODATA:
    return arr_len(sx_ctx->rodata_arr);
  case SECTION_DATA:
    return arr_len(sx_ctx->data_arr);
  case SECTION_BSS:
    return sx_ctx->bss_size;
  default:
    return 0;
  }
}

static int sx_find_lab(const char *name) {
  for (size_t i = 0; i < arr_len(sx_labs); i++)
    if (strcmp(sx_labs[i].name, name) == 0)
      return (int)i;
  return -1;
}

static void sx_def_lab(const char *name) {
  int i = sx_find_lab(name);
  if (i >= 0 && sx_labs[i].defined)
    sx_die("redefined label");
  if (i < 0) {
    sx_label l;
    memset(&l, 0, sizeof l);
    snprintf(l.name, SX_MAX_NAME, "%s", name);
    arr_push(sx_labs, l);
    i = (int)arr_len(sx_labs) - 1;
  }
  sx_labs[i].section = sx_sec;
  sx_labs[i].off = sx_secoff();
  sx_labs[i].defined = 1;
  if (strcmp(name, "_start") == 0) {
    B.has_start = 1;
    B.start_off = sx_labs[i].off;
  }
}

static int sx_is_extern(const char *n) {
  for (size_t i = 0; i < arr_len(B.syms); i++)
    if (B.syms[i].kind == SYM_EXTERN && strcmp(B.syms[i].name, n) == 0)
      return 1;
  return 0;
}

static void sx_extern(const char *n) {
  if (sx_is_extern(n))
    return;
  sym *s = ctx_new_sym(sx_ctx);
  snprintf(s->name, SX_MAX_NAME, "%s", n);
  s->kind = SYM_EXTERN;
  s->section = SECTION_NULL;
  s->off = 0;
}

static int64_t sx_imm(const char *s) {
  int neg = 0;
  if (*s == '-') {
    neg = 1;
    s++;
  } else if (*s == '+')
    s++;
  errno = 0;
  int64_t v = (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
                  ? (int64_t)strtoll(s, NULL, 16)
                  : (int64_t)strtoll(s, NULL, 10);
  if (errno == ERANGE)
    sx_die("immediate out of range");
  return neg ? -v : v;
}

static int sx_is_imm(const char *s) {
  if (!*s)
    return 0;
  if (*s == '-' || *s == '+')
    s++;
  if (!*s)
    return 0;
  if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
    s += 2;
    if (!*s)
      return 0;
    for (; *s; s++)
      if (!isxdigit((unsigned char)*s))
        return 0;
    return 1;
  }
  for (; *s; s++)
    if (!isdigit((unsigned char)*s))
      return 0;
  return 1;
}

static int sx_is_reg(const char *s, uint64_t *idx) {
  if (strcmp(s, "tmp") == 0) {
    *idx = 8;
    return 1;
  }
  if (strcmp(s, "sp") == 0) {
    *idx = 9;
    return 1;
  }
  if (strcmp(s, "fp") == 0) {
    *idx = 10;
    return 1;
  }
  if (s[0] != 'r' || !s[1])
    return 0;
  char *end = NULL;
  long v = strtol(s + 1, &end, 10);
  if (end == s + 1 || *end)
    return 0;
  if (v < 0 || v > 7)
    sx_die2("register out of range (r0..r7, tmp, sp, fp)", s);
  *idx = (uint64_t)v;
  return 1;
}

static void sx_parse_op(const char *s, OPERAND *k, uint64_t *imm, rel *r,
                        char *name) {
  *k = OPERAND_NULL;
  *imm = 0;
  memset(r, 0, sizeof *r);
  name[0] = 0;
  uint64_t idx;
  if (sx_is_reg(s, &idx)) {
    *k = OPERAND_REGISTER;
    *imm = idx;
    return;
  }
  if (sx_is_imm(s)) {
    *k = OPERAND_IMM;
    *imm = (uint64_t)sx_imm(s);
    return;
  }
  *k = OPERAND_LABEL;
  if (!sx_valid_lab(s))
    sx_die2("invalid operand", s);
  snprintf(name, SX_MAX_NAME, "%s", s);
  r->name = name;
}

static int sx_dirname(const char *s, const char *want) {
  if (s[0] == '.')
    s++;
  return strcmp(s, want) == 0;
}

static int sx_is_dir(const char *s, const char *want) {
  if (s[0] == '.')
    s++;
  size_t n = strlen(want);
  if (strncmp(s, want, n) != 0)
    return 0;
  return s[n] == 0 || s[n] == ' ' || s[n] == '\t';
}

static void sx_write(const void *p, size_t n) {
  const uint8_t *b = (const uint8_t *)p;
  if (sx_sec == SECTION_BSS) {
    sx_ctx->bss_size += (uint64_t)n;
    return;
  }
  if (sx_sec == SECTION_TEXT)
    sx_die("data in .text not supported - use .rodata / .data / .bss");
  if (sx_sec == SECTION_RODATA)
    ctx_rodata(sx_ctx, b, n);
  else
    ctx_data(sx_ctx, b, n);
}

static int sx_split_ops(char *s, char out[][SX_MAX_LINE], int max) {
  int n = 0, in_str = 0, esc = 0;
  char *start = s;
  for (char *p = s;; p++) {
    if (*p && in_str) {
      if (esc)
        esc = 0;
      else if (*p == '\\')
        esc = 1;
      else if (*p == '"')
        in_str = 0;
      continue;
    }
    if (*p == '"') {
      in_str = 1;
      continue;
    }
    if (*p == ',' || *p == 0) {
      if (n >= max)
        break;
      size_t k = (size_t)(p - start);
      while (k && (start[k - 1] == ' ' || start[k - 1] == '\t'))
        k--;
      char *t = start;
      while (k && (*t == ' ' || *t == '\t')) {
        t++;
        k--;
      }
      memcpy(out[n], t, k);
      out[n][k] = 0;
      if (out[n][0])
        n++;
      if (!*p)
        break;
      start = p + 1;
    }
  }
  return n;
}

static int sx_parse_str(const char *s, char *out, size_t cap) {
  while (*s == ' ' || *s == '\t')
    s++;
  if (*s != '"')
    sx_die("invalid string literal");
  s++;
  size_t n = 0;
  while (*s) {
    if (*s == '\\' && s[1]) {
      char c = s[1], w = c;
      if (c == 'n')
        w = '\n';
      else if (c == 't')
        w = '\t';
      else if (c == 'r')
        w = '\r';
      else if (c == '0')
        w = 0;
      if (n + 1 >= cap)
        sx_die("string too long");
      out[n++] = w;
      s += 2;
      continue;
    }
    if (*s == '"') {
      out[n] = 0;
      return (int)n;
    }
    if (n + 1 >= cap)
      sx_die("string too long");
    out[n++] = *s++;
  }
  sx_die("unterminated string literal");
  return 0;
}

static void sx_directive(char *line) {
  char *sp = line;
  while (*sp && *sp != ' ' && *sp != '\t')
    sp++;
  char saved = *sp;
  *sp = 0;
  char *rest = saved ? sx_trim(sp + 1) : (char *)"";
  char args[8][SX_MAX_LINE];
  int na = rest[0] ? sx_split_ops(rest, args, 8) : 0;

  if (sx_dirname(line, "string") || sx_dirname(line, "constr")) {
    if (na < 1)
      sx_die("string/constr requires a quoted literal");
    if (sx_sec == SECTION_BSS)
      sx_die("string has no data in .bss, use resb");
    char buf[SX_MAX_LINE];
    int n = sx_parse_str(args[0], buf, sizeof buf);
    buf[n] = 0;
    sx_write(buf, (size_t)n + 1);
    return;
  }
  if (sx_dirname(line, "dq") || sx_dirname(line, "dd") ||
      sx_dirname(line, "dw") || sx_dirname(line, "db")) {
    if (na < 1)
      sx_die("dq/dd/dw/db requires values");
    int wsz = sx_dirname(line, "dq") ? 8 : sx_dirname(line, "dd") ? 4
             : sx_dirname(line, "dw")               ? 2
                                                     : 1;
    for (int k = 0; k < na; k++) {
      int64_t v = sx_imm(args[k]);
      if (wsz == 1 && (v < -128 || v > 255))
        sx_die("db value out of range");
      if (wsz == 2 && (v < -32768 || v > 65535))
        sx_die("dw value out of range");
      uint8_t b[8];
      for (int q = 0; q < 8; q++)
        b[q] = (uint8_t)(v >> (8 * q));
      sx_write(b, (size_t)wsz);
    }
    return;
  }
  if (sx_dirname(line, "resb") || sx_dirname(line, "resq")) {
    if (na < 1)
      sx_die("resb/resq requires a count");
    int64_t n = sx_imm(args[0]);
    if (sx_dirname(line, "resq"))
      n *= 8;
    if (n < 0)
      sx_die("negative resb");
    if (sx_sec == SECTION_BSS) {
      sx_ctx->bss_size += (uint64_t)n;
      return;
    }
    uint8_t z = 0;
    for (int64_t i = 0; i < n; i++)
      sx_write(&z, 1);
    return;
  }
  sx_die("unknown directive");
}

static char *sx_split_lab(char *s, char *out) {
  int in_str = 0;
  for (char *p = s; *p; p++) {
    if (in_str) {
      if (*p == '"')
        in_str = 0;
      continue;
    }
    if (*p == '"') {
      in_str = 1;
      continue;
    }
    if (*p == ':') {
      size_t n = (size_t)(p - s);
      while (n && (s[n - 1] == ' ' || s[n - 1] == '\t'))
        n--;
      if (!n || n >= SX_MAX_NAME)
        return s;
      memcpy(out, s, n);
      out[n] = 0;
      if (!sx_valid_lab(out))
        return s;
      return sx_trim(p + 1);
    }
  }
  return s;
}

static void sx_word(const char *s, char *w, size_t cap);

static void sx_enc(char *mn, WIDTH width, OPERAND oa, uint64_t ia, rel ra,
                   OPERAND ob, uint64_t ib, rel rb, uint64_t ic, int nops,
                   int priv) {
  OPERAND ops[2];
  ops[0] = oa;
  ops[1] = ob;
  masm_ops mo;
  mo.width = width;
  mo.nops = 2;
  mo.ia = ia;
  mo.ib = ib;
  mo.ic = ic;
  mo.nops = nops;
  mo.ra = ra;
  mo.rb = rb;
  B.arch->encoder(sx_ctx, mn, ops, &mo, priv);
}

static void sx_instr_line(char *line) {
  char *sp = line;
  while (*sp && *sp != ' ' && *sp != '\t')
    sp++;
  char saved = *sp;
  *sp = 0;
  char *rest = saved ? sx_trim(sp + 1) : (char *)"";

  WIDTH width = WIDTH_NULL;
  if (rest[0]) {
    char *wsp = rest;
    while (*wsp && *wsp != ' ' && *wsp != '\t')
      wsp++;
    char wch = *wsp;
    *wsp = 0;
    if (strcmp(rest, "byte") == 0)
      width = WIDTH_BYTE;
    else if (strcmp(rest, "word") == 0)
      width = WIDTH_WORD;
    else if (strcmp(rest, "dword") == 0)
      width = WIDTH_DWORD;
    else if (strcmp(rest, "qword") == 0)
      width = WIDTH_QWORD;
    if (width != WIDTH_NULL)
      rest = wch ? sx_trim(wsp + 1) : (char *)"";
    else
      *wsp = wch;
  }

  char ops[4][SX_MAX_LINE];
  int nops = rest[0] ? sx_split_ops(rest, ops, 4) : 0;
  int is_ls3 = 0;
  if (nops == 3) {
    char w3[16];
    sx_word(line, w3, sizeof w3);
    is_ls3 = strcmp(w3, "lod") == 0 || strcmp(w3, "sto") == 0 ||
             strcmp(w3, "sld") == 0;
  }
  if (nops > 2 && !is_ls3)
    sx_die("too many operands");

  sx_instr in;
  memset(&in, 0, sizeof in);
  in.oa = OPERAND_NULL;
  in.ob = OPERAND_NULL;
  snprintf(in.mn, sizeof in.mn, "%s", line);
  in.width = width;
  in.nops = nops;
  in.priv = sx_real;
  in.line = sx_lineno;
  if (nops >= 1)
    sx_parse_op(ops[0], &in.oa, &in.ia, &in.ra, in.name_a);
  if (nops >= 2)
    sx_parse_op(ops[1], &in.ob, &in.ib, &in.rb, in.name_b);
  if (nops == 3) {
    OPERAND k3;
    uint64_t i3;
    rel r3;
    char n3[SX_MAX_NAME];
    sx_parse_op(ops[2], &k3, &i3, &r3, n3);
    if (k3 != OPERAND_IMM)
      sx_die("third operand must be an offset");
    in.ic = i3;
    in.nops = 3;
  }
  arr_push(sx_ins, in);

  masm_line = in.line;
  int save_dry = B.dry;
  B.dry = 1;
  sx_enc(in.mn, in.width, in.oa, in.ia, in.ra, in.ob, in.ib, in.rb, in.ic,
         in.nops, in.priv);
  B.dry = save_dry;
}

static int sx_set_section(const char *p) {
  if (strcmp(p, ".text") == 0 || strcmp(p, "text") == 0)
    sx_sec = SECTION_TEXT;
  else if (strcmp(p, ".rodata") == 0 || strcmp(p, "rodata") == 0)
    sx_sec = SECTION_RODATA;
  else if (strcmp(p, ".data") == 0 || strcmp(p, "data") == 0)
    sx_sec = SECTION_DATA;
  else if (strcmp(p, ".bss") == 0 || strcmp(p, "bss") == 0)
    sx_sec = SECTION_BSS;
  else
    return 0;
  return 1;
}

static int sx_is_label_line(const char *s) {
  size_t n = 0;
  if (!(isalpha((unsigned char)s[0]) || s[0] == '_' || s[0] == '.' ||
        s[0] == '$'))
    return 0;
  while (isalnum((unsigned char)s[n]) || s[n] == '_' || s[n] == '.' ||
         s[n] == '$')
    n++;
  while (s[n] == ' ' || s[n] == '\t')
    n++;
  return s[n] == ':';
}

static void sx_one_line(char *s) {
  if (!*s)
    return;
  if (strcmp(s, ".masm_real") == 0) {
    sx_real = 1;
    return;
  }
  if (strcmp(s, ".masm_fake") == 0) {
    sx_real = 0;
    return;
  }
  char lab[SX_MAX_NAME];
  lab[0] = 0;
  s = sx_split_lab(s, lab);
  if (lab[0]) {
    sx_def_lab(lab);
    sx_instr pin;
    memset(&pin, 0, sizeof pin);
    snprintf(pin.mn, sizeof pin.mn, ".lbl %s", lab);
    pin.line = sx_lineno;
    arr_push(sx_ins, pin);
    masm_line = sx_lineno;
    int save_dry = B.dry;
    B.dry = 1;
    rel z;
    memset(&z, 0, sizeof z);
    sx_enc(pin.mn, WIDTH_NULL, OPERAND_NULL, 0, z, OPERAND_NULL, 0, z, 0, 0,
           sx_real);
    B.dry = save_dry;
  }
  if (!*s)
    return;

  if (strncmp(s, ".section", 8) == 0 || strncmp(s, "section", 7) == 0) {
    char *p = *s == '.' ? sx_trim(s + 8) : sx_trim(s + 7);
    if (!sx_set_section(p))
      sx_die("unknown section");
    return;
  }
  if (sx_set_section(s))
    return;

  if (s[0] == '.' || sx_is_dir(s, "string") || sx_is_dir(s, "constr") ||
      sx_is_dir(s, "resb") || sx_is_dir(s, "resq") || sx_is_dir(s, "ascii") ||
      sx_is_dir(s, "dq") || sx_is_dir(s, "dd") || sx_is_dir(s, "dw") ||
      sx_is_dir(s, "db")) {
    if (strncmp(s, ".globl", 6) == 0 || strncmp(s, ".global", 7) == 0)
      sx_die("use #export instead of .globl");
    char tmp[SX_MAX_LINE];
    snprintf(tmp, sizeof tmp, "%s", s);
    sx_directive(tmp);
    return;
  }
  if (sx_sec != SECTION_TEXT)
    sx_die("instruction outside .text");
  sx_instr_line(s);
}

static void sx_slurp(const char *path);

static void sx_directive_hash(char *d) {
  char *sp = d;
  while (*sp && *sp != ' ' && *sp != '\t')
    sp++;
  char saved = *sp;
  *sp = 0;
  char *rest = saved ? sx_trim(sp + 1) : (char *)"";
  const char *kw = d;

  if (strcmp(kw, "endif") == 0) {
    if (!sx_nif)
      sx_die("endif without ifdef");
    sx_nif--;
    return;
  }
  if (strcmp(kw, "else") == 0) {
    if (!sx_nif)
      sx_die("else without ifdef");
    int parent = 1;
    for (int i = 0; i < sx_nif - 1; i++)
      if (!sx_ifs[i])
        parent = 0;
    sx_ifs[sx_nif - 1] = parent && !sx_ifs[sx_nif - 1];
    return;
  }
  if (strcmp(kw, "ifdef") == 0 || strcmp(kw, "ifndef") == 0) {
    if (!rest[0])
      sx_die2(kw, "needs a name");
    if (sx_nif >= SX_MAX_IF)
      sx_die("ifdef nesting too deep");
    int has = sx_has_def(rest);
    if (strcmp(kw, "ifndef") == 0)
      has = !has;
    sx_ifs[sx_nif++] = sx_taking() && has;
    return;
  }
  if (strcmp(kw, "define") != 0 && strcmp(kw, "include") != 0 &&
      strcmp(kw, "export") != 0 && strcmp(kw, "extern") != 0)
    sx_die2("unknown directive", kw);
  if (!sx_taking())
    return;
  if (strcmp(kw, "define") == 0) {
    if (!rest[0] || !sx_valid_lab(rest))
      sx_die2("bad define name", rest);
    if (sx_has_def(rest))
      return;
    if (sx_ndefs >= SX_MAX_DEFS)
      sx_die("too many defines");
    snprintf(sx_defs[sx_ndefs++], SX_MAX_NAME, "%s", rest);
    return;
  }
  if (strcmp(kw, "include") == 0) {
    if (rest[0] != '"')
      sx_die("include needs \"file\"");
    char *e = strchr(rest + 1, '"');
    if (!e)
      sx_die("include needs \"file\"");
    *e = 0;
    sx_slurp(rest + 1);
    return;
  }
  if (strcmp(kw, "export") == 0) {
    if (!rest[0] || !sx_valid_lab(rest))
      sx_die2("bad export name", rest);
    if (sx_npend >= SX_MAX_PEND)
      sx_die("too many exports");
    snprintf(sx_pend[sx_npend++], SX_MAX_NAME, "%s", rest);
    return;
  }
  if (!rest[0] || !sx_valid_lab(rest))
    sx_die2("bad extern name", rest);
  sx_extern(rest);
}

static void sx_slurp(const char *path) {
  char resolved[SX_MAX_PATH];
  sx_resolve_path(path, resolved, sizeof resolved);
  if (sx_seen(resolved))
    return;
  if (sx_ninc >= SX_MAX_INC)
    sx_die("too many includes");
  snprintf(sx_inc[sx_ninc++], SX_MAX_PATH, "%s", resolved);
  FILE *f = fopen(resolved, "r");
  if (!f) {
    fprintf(stderr, "masm: cannot open %s\n", resolved);
    exit(1);
  }
  char prev[SX_MAX_PATH];
  snprintf(prev, sizeof prev, "%s", sx_cur);
  snprintf(sx_cur, sizeof sx_cur, "%s", resolved);
  char buf[SX_MAX_LINE];
  while (fgets(buf, sizeof buf, f)) {
    char *s = buf;
    for (char *q = s; *q; q++)
      if (*q == ';') {
        *q = 0;
        break;
      }
    s = sx_trim(s);
    if (!*s)
      continue;
    if (*s == '#') {
      sx_directive_hash(sx_trim(s + 1));
      continue;
    }
    if (!sx_taking())
      continue;
    if (s[0] == '[') {
      char *e = strchr(s, ']');
      if (!e)
        sx_die("missing ] in mode directive");
      *e = 0;
      const char *md = s + 1;
      B.real_used = 1;
      if (strcmp(md, "REAL") == 0) {
        sx_real = 1;
        if (sx_taking()) {
          sx_add(".masm_real", 10);
          sx_add("\n", 1);
        }
      } else if (strcmp(md, "FAKE") == 0) {
        sx_real = 0;
        if (sx_taking()) {
          sx_add(".masm_fake", 10);
          sx_add("\n", 1);
        }
      } else if (strcmp(md, "CPU-ENTRY") == 0) {
        if (!sx_real)
          sx_die("[CPU-ENTRY] needs [REAL] on top");
        sx_add("_start:", 7);
        sx_add("\n", 1);
      } else {
        sx_die2("unknown mode directive", md);
      }
      continue;
    }
    if (strcmp(s, ".InterruptEntry") == 0 || strcmp(s, ".SyscallEntry") == 0) {
      if (!sx_real)
        sx_die2("needs [REAL] on top", s);
      if (s[1] == 'I') {
        sx_add("__masm_int:", 12);
        sx_add("\n", 1);
        sx_add("masmint", 7);
      } else {
        sx_add("__masm_sys:", 11);
        sx_add("\n", 1);
        sx_add("masmsys", 7);
      }
      sx_add("\n", 1);
      continue;
    }
    if (strncmp(s, "swc", 3) == 0 && (s[3] == 0 || s[3] == ' ')) {
      if (!sx_real)
        sx_die("swc requires [REAL] on top");
      sx_real = 0;
      if (sx_taking()) {
        sx_add(s, strlen(s));
        sx_add("\n", 1);
        sx_add(".masm_fake", 10);
        sx_add("\n", 1);
        continue;
      }
    }
    if (strncmp(s, ".globl", 6) == 0 || strncmp(s, ".global", 7) == 0)
      sx_die("use #export instead of .globl");
    if (sx_taking()) {
      sx_add(s, strlen(s));
      sx_add("\n", 1);
    }
  }
  fclose(f);
  snprintf(sx_cur, sizeof sx_cur, "%s", prev);
}

static size_t sx_addline(char *dst, size_t at, size_t cap, const char *l) {
  size_t n = strlen(l);
  if (at + n + 1 >= cap) {
    fprintf(stderr, "masm: optimizer buffer full\n");
    exit(1);
  }
  memcpy(dst + at, l, n);
  memcpy(dst + at + n, "\n", 1);
  return at + n + 1;
}

static void sx_word(const char *s, char *w, size_t cap) {
  size_t n = 0;
  while (s[n] && s[n] != ' ' && s[n] != '\t' && s[n] != ':')
    n++;
  if (n >= cap)
    n = cap - 1;
  memcpy(w, s, n);
  w[n] = 0;
}

static int sx_is_jcc(const char *w) {
  for (size_t i = 0; i < sizeof sx_jcc / sizeof sx_jcc[0]; i++)
    if (strcmp(sx_jcc[i], w) == 0)
      return 1;
  return 0;
}

static void sx_expand(void) {
  static char out[SX_MAX_SRC];
  size_t ro = 0, wo = 0;
  while (ro < sx_len) {
    size_t e = ro;
    while (e < sx_len && sx_src[e] != '\n')
      e++;
    int last = e >= sx_len;
    sx_src[e] = 0;
    char *line = sx_src + ro;
    size_t next = e + 1;
    char w[16];
    sx_word(line, w, sizeof w);
    if (w[0] && sx_is_jcc(w) && !sx_is_label_line(line)) {
      char a[80] = "", b[80] = "", c[80] = "";
      int n = sscanf(line + strlen(w), " %79[^,] , %79[^,] , %79s", a, b, c);
      if (n == 3 && a[0] && b[0] && c[0]) {
        char l1[192], l2[96];
        snprintf(l1, sizeof l1, "cmp %s, %s", a, b);
        wo = sx_addline(out, wo, sizeof out, l1);
        snprintf(l2, sizeof l2, "%s %s", w, c);
        wo = sx_addline(out, wo, sizeof out, l2);
        if (last)
          break;
        ro = next;
        continue;
      }
    }
    wo = sx_addline(out, wo, sizeof out, line);
    if (last)
      break;
    ro = next;
  }
  memcpy(sx_src, out, wo);
  sx_len = wo;
  sx_src[wo] = 0;
}

static size_t sx_emit_noploop(char *dst, size_t at, size_t cap, long n,
                              int id) {
  char l[96];
  at = sx_addline(dst, at, cap, "push tmp");
  snprintf(l, sizeof l, "mov tmp, %ld", n);
  at = sx_addline(dst, at, cap, l);
  snprintf(l, sizeof l, "__masm_nop%d:", id);
  at = sx_addline(dst, at, cap, l);
  at = sx_addline(dst, at, cap, "nop");
  at = sx_addline(dst, at, cap, "dec tmp");
  at = sx_addline(dst, at, cap, "test tmp, tmp");
  snprintf(l, sizeof l, "jnz __masm_nop%d", id);
  at = sx_addline(dst, at, cap, l);
  at = sx_addline(dst, at, cap, "pop tmp");
  return at;
}

static int sx_terminal(const char *w) {
  return strcmp(w, "jmp") == 0 || strcmp(w, "b") == 0 ||
         strcmp(w, "ret") == 0;
}

static void sx_optimize(void) {
  if (!B.optimize)
    return;
  const char *arch = B.arch ? B.arch->name : "x86_64";
  int no_loop = strcmp(arch, "wasm32") == 0 || strcmp(arch, "wasm64") == 0;
  static char out[SX_MAX_SRC];
  size_t ro = 0, wo = 0;
  int dead = 0;
  int loops = 0;
  char w[64];
  while (ro < sx_len) {
    size_t e = ro;
    while (e < sx_len && sx_src[e] != '\n')
      e++;
    int last = e >= sx_len;
    sx_src[e] = 0;
    char *line = sx_src + ro;
    size_t next = e + 1;
    if (dead) {
      if (sx_is_label_line(line) || line[0] == '.') {
        dead = 0;
      } else {
        if (last)
          break;
        ro = next;
        continue;
      }
    }
    if (line[0] == '.') {
      wo = sx_addline(out, wo, sizeof out, line);
      if (last)
        break;
      ro = next;
      continue;
    }
    sx_word(line, w, sizeof w);
    if (!sx_is_label_line(line) && strcmp(w, "nop") == 0 && !no_loop) {
      size_t rr = next;
      long run = 1;
      while (rr < sx_len) {
        size_t ee = rr;
        while (ee < sx_len && sx_src[ee] != '\n')
          ee++;
        if (ee < sx_len)
          sx_src[ee] = 0;
        if (strcmp(sx_src + rr, "nop") != 0) {
          if (ee < sx_len)
            sx_src[ee] = '\n';
          break;
        }
        run++;
        rr = ee + 1;
      }
      if (run >= SX_NOP_MIN) {
        wo = sx_emit_noploop(out, wo, sizeof out, run, loops++);
        ro = rr;
        continue;
      }
    }
    wo = sx_addline(out, wo, sizeof out, line);
    if (sx_terminal(w) && !sx_is_label_line(line))
      dead = 1;
    if (last)
      break;
    ro = next;
  }
  memcpy(sx_src, out, wo);
  sx_len = wo;
  sx_src[wo] = 0;
  if (getenv("MASM_DUMP_OPT")) {
    fprintf(stderr, "---OPT SOURCE---\n");
    fprintf(stderr, "%s\n", sx_src);
    fprintf(stderr, "---END---\n");
  }
}

static void sx_resolve(sx_instr *in, int which) {
  OPERAND *k = which ? &in->ob : &in->oa;
  rel *r = which ? &in->rb : &in->ra;
  char *name = which ? in->name_b : in->name_a;
  if (*k != OPERAND_LABEL)
    return;
  int i = sx_find_lab(name);
  r->name = name;
  if (i < 0 || !sx_labs[i].defined) {
    r->section = SECTION_NULL;
    r->adrs = 0;
    r->addend = 0;
    return;
  }
  r->section = sx_labs[i].section;
  r->adrs = sx_labs[i].off;
  r->addend = (int64_t)sx_labs[i].off;
  r->name = name;
}

static void syntax_parse(Context *ctx, char *input_file) {
  sx_ctx = ctx;
  sx_len = 0;
  sx_ninc = 0;
  sx_ndefs = 0;
  sx_nif = 0;
  sx_npend = 0;
  sx_real = 0;
  sx_lineno = 0;
  sx_sec = SECTION_TEXT;
  sx_cur[0] = 0;
  arr_free(sx_labs);
  sx_labs = NULL;
  arr_free(sx_ins);
  sx_ins = NULL;
  B.text_len = 0;

  sx_builtin("ARCH", B.arch ? B.arch->name : "x86_64");
  sx_builtin("FORMAT",
             ctx->format_module_name ? ctx->format_module_name : "elf64");

  sx_slurp(input_file);
  if (sx_nif)
    sx_die("missing endif");
  sx_src[sx_len] = 0;
  sx_expand();
  sx_optimize();

  const char *p = sx_src;
  while (*p) {
    const char *e = p;
    while (*e && *e != '\n')
      e++;
    size_t n = (size_t)(e - p);
    if (n >= SX_MAX_LINE)
      sx_die("line too long");
    char line[SX_MAX_LINE];
    memcpy(line, p, n);
    line[n] = 0;
    sx_lineno++;
    sx_one_line(sx_trim(line));
    p = *e ? e + 1 : e;
  }

  for (int i = 0; i < sx_npend; i++) {
    int li = sx_find_lab(sx_pend[i]);
    if (li < 0 || !sx_labs[li].defined)
      sx_die2("export of undefined label", sx_pend[i]);
    int found = -1;
    for (size_t k = 0; k < arr_len(B.syms); k++)
      if (strcmp(B.syms[k].name, sx_pend[i]) == 0) {
        found = (int)k;
        break;
      }
    sym *s;
    if (found < 0) {
      s = ctx_new_sym(ctx);
      snprintf(s->name, SX_MAX_NAME, "%.63s", sx_pend[i]);
    } else {
      s = &B.syms[found];
    }
    s->kind = SYM_EXPORT;
    s->section = sx_labs[li].section;
    s->off = sx_labs[li].off;
  }

  for (size_t i = 0; i < arr_len(sx_ins); i++) {
    sx_instr *in = &sx_ins[i];
    if (in->mn[0] == '.')
      continue;
    if (in->oa == OPERAND_LABEL && in->name_a[0] &&
        sx_find_lab(in->name_a) < 0 && !sx_is_extern(in->name_a)) {
      sx_lineno = in->line;
      sx_die2("undefined label", in->name_a);
    }
    if (in->ob == OPERAND_LABEL && in->name_b[0] &&
        sx_find_lab(in->name_b) < 0 && !sx_is_extern(in->name_b)) {
      sx_lineno = in->line;
      sx_die2("undefined label", in->name_b);
    }
  }

  B.text_len = 0;
  B.dry = 0;
  for (size_t i = 0; i < arr_len(sx_ins); i++) {
    sx_lineno = sx_ins[i].line;
    masm_line = sx_ins[i].line;
    sx_resolve(&sx_ins[i], 0);
    sx_resolve(&sx_ins[i], 1);
    sx_enc(sx_ins[i].mn, sx_ins[i].width, sx_ins[i].oa, sx_ins[i].ia,
           sx_ins[i].ra, sx_ins[i].ob, sx_ins[i].ib, sx_ins[i].rb,
           sx_ins[i].ic, sx_ins[i].nops, sx_ins[i].priv);
  }
  B.dry = 1;
}

static void syntax_register(void) __attribute__((constructor));
static void syntax_register(void) { register_parser("x26a", syntax_parse); }

#endif
