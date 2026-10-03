#ifndef MASM_CORE_H

#define MASM_CORE_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  size_t len;
  size_t cap;
} arr_header;

#define arr_hdr(a) ((arr_header *)(a) - 1)
#define arr_len(a) ((a) ? arr_hdr(a)->len : 0)

#define arr_init()                                                             \
  ((void *)(calloc(1, sizeof(arr_header)) + sizeof(arr_header)))

#define arr_free(a)                                                            \
  do {                                                                         \
    if (a)                                                                     \
      free(arr_hdr(a));                                                        \
  } while (0)

#define arr_push(a, value)                                                     \
  do {                                                                         \
    if (!(a)) {                                                                \
      arr_header *h = calloc(1, sizeof(arr_header) + 8 * sizeof(*(a)));        \
      h->cap = 8;                                                              \
      (a) = (void *)(h + 1);                                                   \
    } else if (arr_hdr(a)->len >= arr_hdr(a)->cap) {                           \
      arr_header *h = arr_hdr(a);                                              \
      size_t cap = h->cap * 2;                                                 \
      h = realloc(h, sizeof(*h) + cap * sizeof(*(a)));                         \
      h->cap = cap;                                                            \
      (a) = (void *)(h + 1);                                                   \
    }                                                                          \
    (a)[arr_hdr(a)->len++] = (value);                                          \
  } while (0)

#define arr_pop(a) ((a)[--arr_hdr(a)->len])

typedef enum {
	SECTION_NULL,
	SECTION_TEXT,
	SECTION_DATA,
	SECTION_RODATA,
	SECTION_BSS
} SECTION;

typedef enum {
	OPERAND_REGISTER,
	OPERAND_IMM,
	OPERAND_LABEL,
	OPERAND_STRING,
	OPERAND_NULL,
} OPERAND;

typedef struct {
	char *inputFile;
	uint8_t *text_arr; 
	uint8_t *data_arr; 
	uint8_t *rodata_arr;
	uint64_t bss_size;
	char *arch_module_name;
	char *format_module_name;
} Context;

typedef void (*encode)(Context *ctx, char *mnemonic, OPERAND *op_arr, void *imm_arr, int is_priv);
typedef void (*link)  (Context *ctx, char *outputFile);

typedef struct {
	char *name;
	encode encoder;
	uint8_t *interrupt_entry_arr; // interrupt entry handler machine code
	uint8_t *syscall_entry_arr;	// syscall entry handler machine code
} arch_module_t;

typedef struct {
	const char *name;
	uint64_t machine_info;
	uint16_t *relocation_size_arr; // with bits
	uint64_t *relocation_info_arr; // r_info
} format_machine_info_t;

typedef struct {
	const char *name;
	format_machine_info_t *format_machine_info_arr;
} format_module_t;

arch_module_t *arch_registry_arr = NULL;
format_module_t *format_registry_arr = NULL;

arch_module_t* find_arch(char *name) {
	for (size_t i = 0; i < arr_len(arch_registry_arr); i++) {
		if (strcmp(arch_registry_arr[i].name, name) == 0) {
			return &arch_registry_arr[i]; 
		}
	}
}

format_module_t* find_format(char *name) {
	for (size_t i = 0; i < arr_len(format_registry_arr); i++) {
		if (strcmp(format_registry_arr[i].name, name) == 0) {
			return &format_registry_arr[i]; 
		}
	}
}

#endif
